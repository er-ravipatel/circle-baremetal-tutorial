#include "kernel.h"

#include <circle/startup.h>
#include <circle/util.h>
#include <circle/sysconfig.h>
#include <string.h>      

static const char FromKernel[] = "kernel";

CKernel::CKernel ()
: m_ActLED()
, m_Options()
, m_DeviceNameService()
, m_Screen (m_Options.GetWidth (), m_Options.GetHeight ())
, m_Serial ()
, m_ExceptionHandler ()
, m_Interrupt ()
, m_Timer (&m_Interrupt)
, m_Logger (m_Options.GetLogLevel (), &m_Timer)
, m_Scheduler()                        // must be before m_Wlan
, m_EMMC (&m_Interrupt, &m_Timer, &m_ActLED)
, m_FileSystem()
, m_Wlan ("SD:/firmware/")             // firmware path on SD card
{
}

CKernel::~CKernel ()
{
}

bool CKernel::Initialize (void)
{
    bool ok = true;

    // Basic devices
    if (ok) ok = m_Screen.Initialize ();
    if (ok) ok = m_Serial.Initialize (115200);
    if (ok) ok = m_Logger.Initialize (&m_Screen);
    if (ok) ok = m_Interrupt.Initialize ();
    if (ok) ok = m_Timer.Initialize ();

    if (!ok)
    {
        m_Logger.Write (FromKernel, LogPanic, "Basic initialization failed");
        return false;
    }

    // SD card + FatFs (for firmware loading)
    if (ok) ok = m_EMMC.Initialize ();
    if (ok) ok = f_mount (&m_FileSystem, "SD:", 1) == FR_OK;

    if (!ok)
    {
        m_Logger.Write (FromKernel, LogPanic, "SD/FatFs initialization failed");
        return false;
    }

    m_Logger.Write (FromKernel, LogNotice, "Zero2W WiFi Scan Demo starting...");

    // Initialize WiFi (BCM4343x)
    if (!m_Wlan.Initialize ())
    {
        m_Logger.Write (FromKernel, LogError, "WLAN Initialize() FAILED");
        const char *msg = "WLAN Init FAILED\r\n";
        m_Screen.Write (msg, strlen (msg));

        // Still return true so the kernel runs and we can see logs
        return true;
    }

    // Show MAC address
    const CMACAddress *pMAC = m_Wlan.GetMACAddress ();
    if (pMAC != 0)
    {
        CString macStr;
        pMAC->Format (&macStr);

        m_Logger.Write (FromKernel, LogNotice, "WLAN MAC: %s", (const char *) macStr);

        CString line;
        line.Format ("WLAN MAC: %s\r\n", (const char *) macStr);
        m_Screen.Write ((const char *) line, line.GetLength ());
    }

    // Set a default country code to keep the firmware happy with regulatory rules.
    if (!m_Wlan.Control ("country US"))
    {
        m_Logger.Write (FromKernel, LogWarning, "Setting country code failed");
    } 

    const char *msg2 = "Init done. Scanning every 15 seconds...\r\n";
    m_Screen.Write (msg2, strlen (msg2));

    return true;
}

// ---------------------------------------------------------
// Start one WiFi scan
// ---------------------------------------------------------
void CKernel::DoScanOnce ()
{
    const unsigned scanSeconds = 3;

    m_Logger.Write (FromKernel, LogNotice,
                    "Sending WiFi escan request (%u s)", scanSeconds);

    // According to ether4330.c, "escan" is the extended scan command
    // for BCM43xx chips (escan <time>).
    if (!m_Wlan.Control ("escan %u", scanSeconds))
    {
        m_Logger.Write (FromKernel, LogError, "Control(\"escan %u\") failed", scanSeconds);
        return;
    }

    SWiFiNetwork list[64];
    unsigned listCount = 0;
    bool anyResult = false;

    // Poll for results for up to ~10s (20 x 500ms)
    for (unsigned attempt = 0; attempt < 20; ++attempt)
    {
        // Drain all queued scan results
        while (HandleScanResults (list, &listCount, sizeof list / sizeof list[0]))
        {
            anyResult = true;
        }

        if (anyResult)
        {
            break;
        }

        // Use scheduler sleep so WLAN worker tasks can run
        m_Scheduler.MsSleep (500);
    }

    if (!anyResult)
    {
        m_Logger.Write (FromKernel, LogWarning, "No scan result available (timeout)");
        return;
    }

    PrintNetworkList (list, listCount);
}

// ---------------------------------------------------------
// Receive and hex-dump the scan results
// ---------------------------------------------------------
bool CKernel::HandleScanResults (SWiFiNetwork *pList, unsigned *pCount, unsigned maxCount)
{
    unsigned length = 0;

    if (!m_Wlan.ReceiveScanResult (m_ScanBuffer, &length))
    {
        return false;
    }

    // Parse Broadcom escan buffer (brcmf_escan_result / wl_bss_info layout)
    auto le16 = [] (const u8 *p) -> unsigned { return (unsigned) p[0] | ((unsigned) p[1] << 8); };
    auto le32 = [] (const u8 *p) -> unsigned { return (unsigned) p[0] | ((unsigned) p[1] << 8) |
                                                    ((unsigned) p[2] << 16) | ((unsigned) p[3] << 24); };

    if (length < 12)
    {
        m_Logger.Write (FromKernel, LogWarning, "Scan buffer too short");
        return true;
    }

    // Skip buflen/version (unused); keep sync_id to tag scans
    unsigned sync_id  = le16 (m_ScanBuffer + 8);
    unsigned bssCount = le16 (m_ScanBuffer + 10);
    (void) sync_id;

    const u8 *p = m_ScanBuffer + 12;
    unsigned remaining = length > 12 ? length - 12 : 0;

    for (unsigned b = 0; b < bssCount && remaining >= 86; b++)
    {
        /* unsigned bssVersion = le32 (p + 0); */
        unsigned bssLength  = le32 (p + 4);

        if (bssLength == 0 || bssLength > remaining)
        {
            m_Logger.Write (FromKernel, LogWarning,
                            "Skipping BSS %u (len=%u remaining=%u)", b, bssLength, remaining);
            break;
        }

        unsigned ssidLen = p[18];
        if (ssidLen > sizeof pList[0].ssid - 1)
        {
            ssidLen = sizeof pList[0].ssid - 1;
        }

        u8 bssid[6];
        memcpy (bssid, p + 8, sizeof bssid);

        // Deduplicate by BSSID
        bool found = false;
        for (unsigned i = 0; i < *pCount; i++)
        {
            if (memcmp (pList[i].bssid, bssid, sizeof bssid) == 0)
            {
                found = true;
                memcpy (pList[i].ssid, p + 19, ssidLen);
                pList[i].ssid[ssidLen] = '\0';
                pList[i].rssi = (int16_t) le16 (p + 78);
                pList[i].channel = (int) (le16 (p + 72) & 0xF);
                break;
            }
        }

        if (!found && *pCount < maxCount)
        {
            memcpy (pList[*pCount].ssid, p + 19, ssidLen);
            pList[*pCount].ssid[ssidLen] = '\0';
            pList[*pCount].rssi = (int16_t) le16 (p + 78);
            pList[*pCount].channel = (int) (le16 (p + 72) & 0xF);
            memcpy (pList[*pCount].bssid, bssid, sizeof bssid);
            (*pCount)++;
        }

        p += bssLength;
        remaining -= bssLength;
    }

    return true;
}

// ---------------------------------------------------------
// Print WiFi network list (currently just the dummy entry)
// ---------------------------------------------------------
void CKernel::PrintNetworkList (const SWiFiNetwork *pList, unsigned count)
{
    static unsigned s_ScanNumber = 0;
    s_ScanNumber++;

    // Minimal, scrollable output: one line per scan, one line per network
    if (count == 0)
    {
        CString line;
        line.Format ("Scan #%u: no networks found\r\n", s_ScanNumber);
        m_Screen.Write ((const char *) line, line.GetLength ());
        m_Logger.Write (FromKernel, LogNotice, (const char *) line);
        return;
    }

    for (unsigned i = 0; i < count; i++)
    {
        CString line;
        line.Format ("Scan #%u: SSID=\"%s\" RSSI=%d dBm CH=%d\r\n",
                     s_ScanNumber,
                     pList[i].ssid[0] ? pList[i].ssid : "<hidden>",
                     pList[i].rssi,
                     pList[i].channel);

        m_Screen.Write ((const char *) line, line.GetLength ());
        m_Logger.Write (FromKernel, LogNotice, (const char *) line);
    }
}

// ---------------------------------------------------------
// Main loop: periodically trigger scan and blink LED
// ---------------------------------------------------------
TShutdownMode CKernel::Run (void)
{
    m_Logger.Write (FromKernel, LogNotice, "Main loop running...");

    unsigned lastScanSec = 0;

    while (1)
    {
        unsigned sec = 0;
        unsigned usec = 0;

        m_Timer.GetUptime (&sec, &usec);

        // Every 15 seconds: trigger a WiFi scan
        if (sec - lastScanSec >= 15)
        {
            lastScanSec = sec;
            DoScanOnce ();
        }

        // Blink LED every second
        if ((sec % 2) == 0)
            m_ActLED.On ();
        else
            m_ActLED.Off ();

        // Let the cooperative scheduler run WiFi worker tasks
        m_Scheduler.MsSleep (50);
    }

    return ShutdownHalt;
}

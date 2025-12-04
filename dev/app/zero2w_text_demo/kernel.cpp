#include "kernel.h"

#include <circle/device.h>
#include <circle/startup.h>
#include <string.h>

static const char FromKernel[] = "kernel";

CKernel::CKernel (void)
:   m_ActLED(),
    m_Options(),
    m_DeviceNameService(),
    m_Screen (m_Options.GetWidth(), m_Options.GetHeight()),
    m_Serial(),
    m_ExceptionHandler(),
    m_Interrupt(),
    m_Timer (&m_Interrupt),
    m_Logger (m_Options.GetLogLevel(), &m_Timer)
{
    // Blink LED at startup
    m_ActLED.Blink (3);
}

CKernel::~CKernel (void)
{
}

boolean CKernel::Initialize (void)
{
    boolean bOK = TRUE;

    // 1) Screen
    if (bOK)
        bOK = m_Screen.Initialize();

    // 2) UART
    if (bOK)
        bOK = m_Serial.Initialize (115200);

    // 3) Logger (decide log device)
    if (bOK)
    {
        CDevice *pTarget =
            m_DeviceNameService.GetDevice (m_Options.GetLogDevice(), FALSE);

        if (pTarget == 0)
        {
            // Fallback: log to screen
            pTarget = &m_Screen;
        }

        bOK = m_Logger.Initialize (pTarget);
    }

    // 4) Interrupts
    if (bOK)
        bOK = m_Interrupt.Initialize();

    // 5) Timer
    if (bOK)
        bOK = m_Timer.Initialize();

    if (bOK)
        m_Logger.Write (FromKernel, LogNotice,
                        "CKernel::Initialize() successful");
    else
        m_Logger.Write (FromKernel, LogPanic,
                        "CKernel::Initialize() failed");

    return bOK;
}

static void ScreenPrint (CScreenDevice &screen, const char *text)
{
    screen.Write (text, strlen(text));
}

// Simple helper: format "Uptime: <seconds> seconds\r\n" into buffer
static void FormatUptime(char *buffer, unsigned size, unsigned seconds)
{
    if (size == 0)
        return;

    const char prefix[] = "Uptime: ";
    const char suffix[] = " seconds\r\n";

    unsigned pos = 0;

    // Copy prefix
    unsigned prefix_len = sizeof(prefix) - 1;
    if (prefix_len > size - 1) prefix_len = size - 1;
    memcpy(buffer + pos, prefix, prefix_len);
    pos += prefix_len;

    // Convert seconds to decimal digits (into tmp, reversed)
    char tmp[16];
    unsigned tpos = 0;

    if (seconds == 0)
    {
        tmp[tpos++] = '0';
    }
    else
    {
        while (seconds != 0 && tpos < sizeof(tmp))
        {
            tmp[tpos++] = char('0' + (seconds % 10));
            seconds /= 10;
        }
    }

    // Copy digits in correct order into buffer
    while (tpos > 0 && pos < size - 1)
    {
        buffer[pos++] = tmp[--tpos];
    }

    // Copy suffix
    unsigned suffix_len = sizeof(suffix) - 1;
    if (suffix_len > size - 1 - pos) suffix_len = size - 1 - pos;
    memcpy(buffer + pos, suffix, suffix_len);
    pos += suffix_len;

    // Null-terminate
    buffer[pos] = '\0';
}


TShutdownMode CKernel::Run (void)
{
    ScreenPrint (m_Screen, "\n");
    ScreenPrint (m_Screen,
        "=============================================\r\n");
    ScreenPrint (m_Screen,
        " Circle v50 - Zero 2 W Text Demo (Tutorial 1)\r\n");
    ScreenPrint (m_Screen,
        "---------------------------------------------\r\n");
    ScreenPrint (m_Screen,
        " This program:\r\n");
    ScreenPrint (m_Screen,
        "  - Initializes HDMI text console\r\n");
    ScreenPrint (m_Screen,
        "  - Initializes UART + logger\r\n");
    ScreenPrint (m_Screen,
        "  - Shows uptime counter on screen and UART\r\n");
    ScreenPrint (m_Screen,
        "---------------------------------------------\r\n\r\n");

    m_Logger.Write (FromKernel, LogNotice,
                    "Zero 2 W text demo started");

    unsigned lastTime = m_Timer.GetTime();  // seconds since boot
    char buffer[128];

    while (1)
    {
        // Wait for next second tick
        while (m_Timer.GetTime() == lastTime)
        {
            // spin
        }

        lastTime = m_Timer.GetTime();

        // Build "Uptime: X seconds\r\n" into buffer
        FormatUptime(buffer, sizeof(buffer), lastTime);

        // Write to screen
        m_Screen.Write(buffer, strlen(buffer));

        // Log to UART (logger does its own formatting)
        m_Logger.Write(FromKernel, LogNotice,
                    "Uptime = %u seconds", lastTime);
    }

    // Not reached
    // return ShutdownHalt;
}

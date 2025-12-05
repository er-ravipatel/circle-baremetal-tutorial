#ifndef _kernel_h
#define _kernel_h

#include <circle/types.h>
#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/screen.h>
#include <circle/serial.h>
#include <circle/sched/scheduler.h>
#include <circle/exceptionhandler.h>
#include <circle/interrupt.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/string.h>      // CString

#include <SDCard/emmc.h>
#include <fatfs/ff.h>

// WLAN driver (BCM4343x / Zero 2 W WiFi)
#include <wlan/bcm4343.h>

enum TShutdownMode
{
    ShutdownHalt,
    ShutdownReboot
};

// Simple structure for one WiFi network entry
struct SWiFiNetwork
{
    char ssid[33];  // zero-terminated SSID (max 32 chars)
    int  rssi;      // signal strength (dBm, TODO: fill later)
    int  channel;   // channel number (0 if unknown)
    u8   bssid[6];  // AP MAC for deduplication
};

class CKernel
{
public:
    CKernel ();
    ~CKernel ();

    bool Initialize (void);
    TShutdownMode Run (void);

private:
    void DoScanOnce ();
    bool HandleScanResults (SWiFiNetwork *pList, unsigned *pCount, unsigned maxCount);
    void PrintNetworkList (const SWiFiNetwork *pList, unsigned count);

private:
    CActLED             m_ActLED;
    CKernelOptions      m_Options;
    CDeviceNameService  m_DeviceNameService;
    CScreenDevice       m_Screen;
    CSerialDevice       m_Serial;
    CExceptionHandler   m_ExceptionHandler;
    CInterruptSystem    m_Interrupt;
    CTimer              m_Timer;
    CLogger             m_Logger;

    CScheduler          m_Scheduler;   // global scheduler needed by WLAN
    CEMMCDevice         m_EMMC;        // SD/eMMC controller for "SD:"
    FATFS               m_FileSystem;  // FatFs mount info

    CBcm4343Device      m_Wlan;        // WiFi device (uses CScheduler internally)

    u8                  m_ScanBuffer[2048]; // raw scan buffer (FRAME_BUFFER_SIZE is 2048)
};

#endif

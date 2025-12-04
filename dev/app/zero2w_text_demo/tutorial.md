👨‍👩‍👧 Part A — Grown-ups Set Up the Workshop (One-Time Setup)

This part prepares the computer so kids can start from Part B.

A1. Create the workspace folder
mkdir -p ~/workspace/circle-baremetal-tutorial
cd ~/workspace/circle-baremetal-tutorial

A2. Install required tools (Ubuntu)
sudo apt update
sudo apt install -y git make build-essential gcc-arm-none-eabi

A3. Clone Circle into dev/circle
cd ~/workspace/circle-baremetal-tutorial
mkdir dev
cd dev
git clone https://github.com/rsta2/circle.git


Folder layout now:

~/workspace/circle-baremetal-tutorial/dev/
    circle/

A4. Configure Circle for Raspberry Pi Zero 2 W

Zero 2 W uses:

RASPPI = 3

AARCH = 32

Run:

cd ~/workspace/circle-baremetal-tutorial/dev/circle
./configure -r 3

A5. Build Circle
cd ~/workspace/circle-baremetal-tutorial/dev/circle
./makeall


This produces all the necessary Circle libraries.

🧒 Part B — Kids Build Their First Tiny App

Now the kid becomes the engineer!
We will create:

~/workspace/circle-baremetal-tutorial/dev/app/zero2w_text_demo/


Inside it, the child will create:

Makefile

main.cpp

kernel.h

kernel.cpp

And then build their first bare-metal Raspberry Pi program.

⭐ Folder Structure for the Kid
dev/
  circle/                ← toolbox (already built)
  app/
    zero2w_text_demo/   ← your first tiny computer app

📝 B1. Create App Folder
cd ~/workspace/circle-baremetal-tutorial/dev
mkdir -p app/zero2w_text_demo
cd app/zero2w_text_demo

📄 B2. Create Makefile

This tells the computer how to build the tiny OS.

nano Makefile


Paste this:

# Tell the app where the Circle framework is
CIRCLEHOME = ../circle

# Our source files
OBJS = main.o kernel.o

# Link with Circle library
LIBS = $(CIRCLEHOME)/lib/libcircle.a

# Include Circle build rules
include $(CIRCLEHOME)/Rules.mk
-include $(DEPS)


Save + exit.

📄 B3. Create kernel.h
nano kernel.h


Paste:

#ifndef _kernel_h
#define _kernel_h

#include <circle/actled.h>
#include <circle/koptions.h>
#include <circle/devicenameservice.h>
#include <circle/screen.h>
#include <circle/serial.h>
#include <circle/exceptionhandler.h>
#include <circle/interrupt.h>
#include <circle/timer.h>
#include <circle/logger.h>
#include <circle/types.h>

enum TShutdownMode
{
    ShutdownNone,
    ShutdownHalt,
    ShutdownReboot
};

class CKernel
{
public:
    CKernel (void);
    ~CKernel (void);

    boolean Initialize (void);
    TShutdownMode Run (void);

private:
    CActLED            m_ActLED;
    CKernelOptions     m_Options;
    CDeviceNameService m_DeviceNameService;
    CScreenDevice      m_Screen;
    CSerialDevice      m_Serial;
    CExceptionHandler  m_ExceptionHandler;
    CInterruptSystem   m_Interrupt;
    CTimer             m_Timer;
    CLogger            m_Logger;
};

#endif

📄 B4. Create kernel.cpp
nano kernel.cpp


Paste:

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
    m_ActLED.Blink (3);
}

CKernel::~CKernel (void)
{
}

boolean CKernel::Initialize (void)
{
    boolean bOK = TRUE;

    if (bOK) bOK = m_Screen.Initialize();
    if (bOK) bOK = m_Serial.Initialize (115200);

    if (bOK)
    {
        CDevice *pTarget =
            m_DeviceNameService.GetDevice (m_Options.GetLogDevice(), FALSE);

        if (!pTarget)
            pTarget = &m_Screen;

        bOK = m_Logger.Initialize (pTarget);
    }

    if (bOK) bOK = m_Interrupt.Initialize();
    if (bOK) bOK = m_Timer.Initialize();

    if (bOK)
        m_Logger.Write (FromKernel, LogNotice, "CKernel::Initialize() successful");
    else
        m_Logger.Write (FromKernel, LogPanic, "CKernel::Initialize() failed");

    return bOK;
}

static void ScreenPrint (CScreenDevice &screen, const char *text)
{
    screen.Write (text, strlen (text));
}

static void FormatUptime (char *buffer, unsigned size, unsigned seconds)
{
    if (size == 0) return;

    const char prefix[] = "Uptime: ";
    const char suffix[] = " seconds\r\n";

    unsigned pos = 0;
    unsigned prefix_len = sizeof(prefix)-1;

    if (prefix_len > size-1) prefix_len = size-1;
    memcpy(buffer+pos, prefix, prefix_len);
    pos += prefix_len;

    char tmp[16];
    unsigned tpos = 0;

    if (seconds == 0)
    {
        tmp[tpos++] = '0';
    }
    else
    {
        while (seconds && tpos < sizeof(tmp))
        {
            tmp[tpos++] = '0' + (seconds % 10);
            seconds /= 10;
        }
    }

    while (tpos && pos < size-1)
    {
        buffer[pos++] = tmp[--tpos];
    }

    unsigned suffix_len = sizeof(suffix)-1;
    if (suffix_len > size-1-pos)
        suffix_len = size-1-pos;
    memcpy(buffer+pos, suffix, suffix_len);
    pos += suffix_len;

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

    unsigned lastTime = m_Timer.GetTime();
    char buffer[128];

    while (1)
    {
        while (m_Timer.GetTime() == lastTime) {}

        lastTime = m_Timer.GetTime();

        FormatUptime (buffer, sizeof(buffer), lastTime);

        m_Screen.Write (buffer, strlen(buffer));

        m_Logger.Write (FromKernel, LogNotice,
                        "Uptime = %u seconds", lastTime);
    }

    return ShutdownHalt;
}

📄 B5. Create main.cpp
nano main.cpp


Paste:

#include "kernel.h"
#include <circle/startup.h>

int main (void)
{
    CKernel Kernel;

    if (!Kernel.Initialize())
    {
        halt();
        return EXIT_HALT;
    }

    TShutdownMode Mode = Kernel.Run();

    switch (Mode)
    {
    case ShutdownReboot:
        reboot();
        return EXIT_REBOOT;

    case ShutdownHalt:
    default:
        halt();
        return EXIT_HALT;
    }
}

🔨 B6. Build the Program
cd ~/workspace/circle-baremetal-tutorial/dev/app/zero2w_text_demo
make clean
make -j4


If successful:

kernel8-32.img


This is your tiny operating system.

💾 B7. Prepare the SD Card

Identify card with:

sudo dmesg


Assume it is /dev/sdf.

Format steps:

sudo parted /dev/sdf mklabel msdos
sudo parted -a opt /dev/sdf mkpart primary fat32 1MiB 100%
sudo mkfs.vfat -F32 /dev/sdf1
sudo mkdir -p /mnt/sdboot
sudo mount /dev/sdf1 /mnt/sdboot

Copy firmware from Circle
cd ~/workspace/circle-baremetal-tutorial/dev/circle/boot
make
sudo cp bootcode.bin start*.elf fixup*.dat /mnt/sdboot/

Create config.txt
sudo nano /mnt/sdboot/config.txt


Paste:

arm_64bit=0
kernel=kernel8-32.img
hdmi_force_hotplug=1
disable_overscan=1

Copy your kernel
cd ~/workspace/circle-baremetal-tutorial/dev/app/zero2w_text_demo
sudo cp kernel8-32.img /mnt/sdboot/
sudo sync
sudo umount /mnt/sdboot

🚀 B8. Boot on Raspberry Pi Zero 2 W

Insert SD

Connect HDMI

Connect power

You should see:

Uptime: 1 seconds
Uptime: 2 seconds
Uptime: 3 seconds
...


Congratulations — you built a bare-metal OS!
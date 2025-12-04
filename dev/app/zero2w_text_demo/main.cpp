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

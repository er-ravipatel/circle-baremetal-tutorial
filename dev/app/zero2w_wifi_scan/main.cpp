#include "kernel.h"
#include <circle/startup.h>

int main (void)
{
    CKernel Kernel;

    if (!Kernel.Initialize ())
    {
        return EXIT_HALT;
    }

    TShutdownMode mode = Kernel.Run ();

    switch (mode)
    {
    case ShutdownReboot:
        return EXIT_REBOOT;

    case ShutdownHalt:
    default:
        return EXIT_HALT;
    }
}

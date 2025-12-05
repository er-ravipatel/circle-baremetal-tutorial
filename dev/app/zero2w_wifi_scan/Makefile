# Point to the Circle framework (parallel directory)
CIRCLEHOME = ../../circle

OBJS = main.o kernel.o

# Link order: more specific (addons, net) first, core (libcircle) last
LIBS = \
    $(CIRCLEHOME)/addon/fatfs/libfatfs.a \
    $(CIRCLEHOME)/addon/SDCard/libsdcard.a \
    $(CIRCLEHOME)/addon/wlan/libwlan.a \
    $(CIRCLEHOME)/lib/net/libnet.a \
    $(CIRCLEHOME)/lib/sched/libsched.a \
    $(CIRCLEHOME)/lib/usb/libusb.a \
    $(CIRCLEHOME)/lib/input/libinput.a \
    $(CIRCLEHOME)/lib/fs/libfs.a \
    $(CIRCLEHOME)/lib/libcircle.a

include $(CIRCLEHOME)/Rules.mk
-include $(DEPS)

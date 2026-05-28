#$Id: Makefile,v 1.2 2004/05/01 14:53:48 morsiani Exp morsiani $
# Makefile for mips-linux
#
# Edited for uMPS v3 by MikeyG on 2020/04/14

# Simplistic search for the umps3 installation prefix.
ifneq ($(wildcard /usr/bin/umps3),)
	UMPS3_DIR_PREFIX = /usr
	LIBDIR          = $(UMPS3_DIR_PREFIX)/lib/x86_64-linux-gnu/umps3
else
	UMPS3_DIR_PREFIX = /usr/local
	LIBDIR          = $(UMPS3_DIR_PREFIX)/lib/umps3
endif

INCDIR  = $(UMPS3_DIR_PREFIX)/include/umps3/umps
SUPDIR  = $(UMPS3_DIR_PREFIX)/share/umps3
TDEFS   = h/print.h h/tconst.h $(INCDIR)/libumps.h Makefile

CFLAGS        = -ffreestanding -ansi -c -mips1 -mabi=32 -mfp32 -mno-gpopt -G 0 -fno-pic -mno-abicalls
LDAOUTFLAGS   = -G 0 -nostdlib -T $(SUPDIR)/umpsaout.ldscript
LDCOREFLAGS   = -G 0 -nostdlib -T $(SUPDIR)/umpscore.ldscript
CC            = mipsel-linux-gnu-gcc
LD            = mipsel-linux-gnu-ld
AS            = mipsel-linux-gnu-as -KPIC
EF            = umps3-elf2umps
UDEV          = umps3-mkdev

DISK_NAMES     = disk0 disk1
DISK_IMAGES    = $(patsubst %,%.umps,$(DISK_NAMES))

# Final targets
.PHONY: all flash disks clean

all: flash disks

flash: flashTest.umps diskIOtest.umps

disks: $(DISK_IMAGES)

# Standard build pipeline for object files and linked targets
%.o: %.c $(TDEFS)
	$(CC) $(CFLAGS) $<

%.t: %.o print.o $(LIBDIR)/crti.o
	$(LD) $(LDAOUTFLAGS) $(LIBDIR)/crti.o $< print.o $(LIBDIR)/libumps.o -o $@

%.t.aout.umps: %.t
	$(EF) -a $<

%.umps: %.t.aout.umps
	$(UDEV) -f $@ $<

# Flash device creation rule
flashTest.umps: flashTest.t.aout.umps
	$(UDEV) -f $@ $<

# DiskIO test files - all created from the same source
diskIOtest.umps: diskIOtest.t.aout.umps
	$(UDEV) -f $@ $<

# Empty disk image creation rule
$(DISK_IMAGES):
	$(UDEV) -d $@

# Clean up all generated files
clean:
	rm -f *.o *.t *.t.aout.umps *.umps
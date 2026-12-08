# Blueberry OS build.  Needs: gcc (32-bit target), as, ld, objcopy, python3.
#   make          kernel + boot loader + BlueberryOS.iso
#   make clean
CC      := gcc
CFLAGS  := -m32 -ffreestanding -fno-pic -fno-pie -O2 -fno-stack-protector -mno-sse -mno-mmx -mfpmath=387 \
           -fno-math-errno -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib -Wall -Wno-misleading-indentation -Iinclude

SRC_C := kernel/main.c kernel/string.c kernel/heap.c kernel/timer.c kernel/rtc.c kernel/util.c \
         drivers/framebuffer.c drivers/mouse.c drivers/usb.c \
         gfx/layer.c gfx/draw.c gfx/text.c gfx/tex.c gfx/blur.c \
         ui/anim.c ui/boot_screen.c ui/wallpaper.c ui/lock_screen.c ui/status_bar.c ui/phone.c \
         ui/home_screen.c ui/app_window.c ui/cursor.c ui/debug_overlay.c ui/shell.c ui/ui_main.c ui/kit/kit.c \
         framework/app_manager.c apps/system/system_apps.c \
         apps/system/phone/phone.c apps/system/phone/phone_data.c apps/system/phone/phone_favorites.c apps/system/phone/phone_recents.c apps/system/phone/phone_contacts.c apps/system/phone/phone_keypad.c \
         assets/font.c assets/icons.c assets/inflate.c
OBJ   := $(patsubst %.c,build/%.o,$(SRC_C)) build/kernel/entry.o

all: BlueberryOS.iso

build/%.o: %.c $(wildcard include/*.h)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

build/kernel/entry.o: kernel/entry.S
	@mkdir -p $(dir $@)
	$(CC) -m32 -c $< -o $@

build/kernel.elf: $(OBJ) kernel/link.ld
	ld -m elf_i386 -T kernel/link.ld -o $@ $(OBJ)

build/KERNEL.BIN: build/kernel.elf
	objcopy -O binary $< $@
	@ls -l $@

build/BOOT.BIN: boot/boot.S
	as --32 -o build/boot.o $<
	ld -m elf_i386 -Ttext 0x7C00 --oformat binary -o $@ build/boot.o 2>/dev/null

BlueberryOS.iso: build/KERNEL.BIN build/BOOT.BIN boot/mbr.bin README.TXT
	cp boot/mbr.bin README.TXT build/
	cd build && python3 ../tools/mkiso.py 2>/dev/null
	cp build/BlueberryOS.iso $@

clean:
	rm -rf build/* BlueberryOS.iso
.PHONY: all clean

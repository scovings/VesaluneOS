# Nuke built-in rules.
.SUFFIXES:

# Delete the target of a failed recipe.
.DELETE_ON_ERROR:

# Default user QEMU flags. These are appended to the QEMU command calls.
QEMUFLAGS := -m 2G -serial stdio
QEMU_MACHINE := -M q35
QEMU_CPU :=
# Use legacy PS/2 input devices during early development.
QEMU_DEVICES :=

override QEMUFLAGS := \
    $(QEMU_MACHINE) \
    $(QEMU_CPU) \
    $(QEMU_DEVICES) \
    $(QEMUFLAGS)
override QEMU_UEFI_FW := \
    -drive if=pflash,unit=0,format=raw,file=edk2-ovmf-bins/ovmf-code-x86_64.fd,readonly=on

override IMAGE_NAME := VesaluneOS

# User controllable size of the HDD image, in MiB.
HDD_SIZE := 64

# Internal HDD geometry that should not be changed by the user. Older mtools
# require one; 64 heads of 32 sectors make a cylinder exactly 1 MiB in size.
override HDD_HEADS := 64
override HDD_SECTORS_PER_TRACK := 32
override HDD_CYLINDER_SECTORS := $(shell echo $$(( $(HDD_HEADS) * $(HDD_SECTORS_PER_TRACK) )))

# Internal HDD partition layout that should not be changed by the user. sgdisk
# lays the partition out as GPT before converting the table to MBR, so the
# first and last cylinders are left to the GPT structures.
override HDD_PART_START := $(HDD_CYLINDER_SECTORS)
override HDD_PART_SECTORS := $(shell echo $$(( ($(HDD_SIZE) - 2) * $(HDD_CYLINDER_SECTORS) )))
override HDD_PART_END := $(shell echo $$(( $(HDD_PART_START) + $(HDD_PART_SECTORS) - 1 )))
override HDD_PART_OFFSET := $(shell echo $$(( $(HDD_PART_START) * 512 )))

# Toolchain for building the 'limine' executable for the host.
HOST_CC := cc
HOST_CFLAGS := -g -O2 -pipe
HOST_CPPFLAGS :=
HOST_LDFLAGS :=
HOST_LIBS :=

.PHONY: all
all: $(IMAGE_NAME).iso

.PHONY: all-hdd
all-hdd: $(IMAGE_NAME).hdd

.PHONY: run
run: run-uefi

.PHONY: run-bios
run-bios: $(IMAGE_NAME).iso
	qemu-system-x86_64 \
		-cdrom $(IMAGE_NAME).iso \
		-boot d \
		$(QEMUFLAGS)

.PHONY: run-uefi
run-uefi: edk2-ovmf-bins $(IMAGE_NAME).iso
	qemu-system-x86_64 \
		-cdrom $(IMAGE_NAME).iso \
		$(QEMUFLAGS) \
		$(QEMU_UEFI_FW)

.PHONY: test-uefi
test-uefi: edk2-ovmf-bins $(IMAGE_NAME).iso
	python3 tests/uefi_smoke.py qemu-system-x86_64 \
		$(QEMU_MACHINE) $(QEMU_CPU) $(QEMU_DEVICES) -m 2G \
		-cdrom $(IMAGE_NAME).iso $(QEMU_UEFI_FW) \
		-display none -monitor none -serial stdio -no-reboot

.PHONY: test-framebuffer
test-framebuffer: kernel/.deps-obtained
	stage=$$(mktemp -d) && \
		trap 'rm -rf "$$stage"' EXIT && \
		trap 'exit 1' HUP INT TERM && \
		$(HOST_CC) -std=gnu11 -Wall -Wextra -Werror \
			-fsanitize=undefined -fno-sanitize-recover=all \
			-I kernel/src -I kernel/limine-protocol/include \
			tests/framebuffer.c kernel/src/graphics/gfx.c -o "$$stage/framebuffer" && \
		"$$stage/framebuffer"

.PHONY: debug
debug: edk2-ovmf-bins $(IMAGE_NAME).iso
	qemu-system-x86_64 \
		-cdrom $(IMAGE_NAME).iso \
		$(QEMUFLAGS) \
		$(QEMU_UEFI_FW) \
		-no-reboot -no-shutdown \
		-d int,guest_errors \
		-D qemu-debug.log

.PHONY: debug-gdb
debug-gdb: edk2-ovmf-bins $(IMAGE_NAME).iso
	qemu-system-x86_64 \
		-cdrom $(IMAGE_NAME).iso \
		$(QEMUFLAGS) \
		$(QEMU_UEFI_FW) \
		-gdb tcp:127.0.0.1:1234 -S

.PHONY: run-hdd
run-hdd: $(IMAGE_NAME).hdd
	qemu-system-x86_64 \
		-hda $(IMAGE_NAME).hdd \
		$(QEMUFLAGS)

.PHONY: run-hdd-uefi
run-hdd-uefi: edk2-ovmf-bins $(IMAGE_NAME).hdd
	qemu-system-x86_64 \
		-hda $(IMAGE_NAME).hdd \
		$(QEMUFLAGS) \
		$(QEMU_UEFI_FW)

override OVMF_SHA256 := b429665f0bba3bd03bdd147508130cc3ff29e195d615711ed0bda89b61455526
override LIMINE_SHA256 := 1bd3116e73f58024abd4b288e6045aa5b2b74a3be5326820c7b06a0a9a6d30e6

.INTERMEDIATE: edk2-ovmf-bins.tar.gz
edk2-ovmf-bins.tar.gz:
	sh scripts/download-archive.sh "$@" "$(OVMF_SHA256)" \
		https://github.com/osdev0/edk2-ovmf-stable-bins/releases/download/20261124T171634Z/edk2-ovmf-bins.tar.gz

edk2-ovmf-bins: edk2-ovmf-bins.tar.gz
	printf "%s  %s\n" "$(OVMF_SHA256)" "$<" | sha256sum -c -
	rm -rf edk2-ovmf-bins
	tar -xzf edk2-ovmf-bins.tar.gz

.INTERMEDIATE: limine-binary.tar.gz
limine-binary.tar.gz:
	sh scripts/download-archive.sh "$@" "$(LIMINE_SHA256)" \
		https://github.com/Limine-Bootloader/Limine/releases/download/v12.11.3/limine-binary.tar.gz

# Date the source by the tarball, not the release inside it, so that what
# is made from it is remade whenever it is extracted. Not by the clock, as
# some touch use a finer one than file writes, dating it after what follows.
limine-binary/limine.c: limine-binary.tar.gz
	printf "%s  %s\n" "$(LIMINE_SHA256)" "$<" | sha256sum -c -
	rm -rf limine-binary
	tar -xzf limine-binary.tar.gz
	touch -r limine-binary.tar.gz $@

# The utility depends on records of the variables it is built with, named
# after them, which are compared here and remade when they differ. They are
# made after extracting, which removes them.
override VARSFILES := $(addprefix limine-binary/,HOST_CC HOST_CFLAGS HOST_CPPFLAGS HOST_LDFLAGS HOST_LIBS)
override CHANGED_VARSFILES := $(foreach f,$(VARSFILES),$(shell printf '%s\n' '$(subst ','\'',$($(notdir $(f))))' | cmp -s - $(f) 2>/dev/null || echo $(f)))
.PHONY: FORCE
FORCE:
$(CHANGED_VARSFILES): FORCE
$(VARSFILES): limine-binary/limine.c
	@printf '%s\n' '$(subst ','\'',$($(notdir $@)))' > $@

# Remove the utility first, as its makefile does not track the toolchain.
limine-binary/limine: limine-binary/limine.c $(VARSFILES)
	rm -f $@
	$(MAKE) -C limine-binary \
		CC="$(HOST_CC)" \
		CFLAGS="$(HOST_CFLAGS)" \
		CPPFLAGS="$(HOST_CPPFLAGS)" \
		LDFLAGS="$(HOST_LDFLAGS)" \
		LIBS="$(HOST_LIBS)"

kernel/.deps-obtained:
	./kernel/get-deps

.PHONY: kernel
kernel: kernel/.deps-obtained
	$(MAKE) -C kernel

$(IMAGE_NAME).iso: limine-binary/limine kernel
	rm -rf iso_root
	mkdir -p iso_root/boot
	mkdir -p iso_root/licenses
	cp LICENSE iso_root/licenses/VesaluneOS.txt
	cp licenses/*.txt iso_root/licenses/
	cp kernel/bin/kernel iso_root/boot/
	strip --strip-debug iso_root/boot/kernel
	mkdir -p iso_root/boot/limine
	cp limine.conf limine-binary/limine-bios.sys limine-binary/limine-bios-cd.bin limine-binary/limine-uefi-cd.bin iso_root/boot/limine/
	mkdir -p iso_root/EFI/BOOT
	cp limine-binary/BOOTX64.EFI iso_root/EFI/BOOT/
	cp limine-binary/BOOTIA32.EFI iso_root/EFI/BOOT/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
		-no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
		-apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
		-efi-boot-part --efi-boot-image --protective-msdos-label \
		iso_root -o $(IMAGE_NAME).iso
	./limine-binary/limine bios-install $(IMAGE_NAME).iso
	rm -rf iso_root

$(IMAGE_NAME).hdd: limine-binary/limine kernel
	rm -f $(IMAGE_NAME).hdd
	dd if=/dev/null bs=1024k seek=$(HDD_SIZE) of=$(IMAGE_NAME).hdd
	PATH=$$PATH:/usr/sbin:/sbin sgdisk $(IMAGE_NAME).hdd -n 1:$(HDD_PART_START):$(HDD_PART_END) -t 1:ef00 -m 1
	./limine-binary/limine bios-install $(IMAGE_NAME).hdd
	mformat -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) -T $(HDD_PART_SECTORS) -h $(HDD_HEADS) -s $(HDD_SECTORS_PER_TRACK) ::
	mmd -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) ::/EFI ::/EFI/BOOT ::/boot ::/boot/limine ::/licenses
	mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) LICENSE ::/licenses/VesaluneOS.txt
	mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) licenses/*.txt ::/licenses/
	stage=$$(mktemp -d) && \
		trap 'rm -rf "$$stage"' EXIT && \
		trap 'exit 1' HUP INT TERM && \
		cp kernel/bin/kernel "$$stage/kernel" && \
		strip --strip-debug "$$stage/kernel" && \
		mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) "$$stage/kernel" ::/boot/
	mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) limine.conf limine-binary/limine-bios.sys ::/boot/limine
	mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) limine-binary/BOOTX64.EFI ::/EFI/BOOT
	mcopy -i $(IMAGE_NAME).hdd@@$(HDD_PART_OFFSET) limine-binary/BOOTIA32.EFI ::/EFI/BOOT

.PHONY: clean
clean:
	$(MAKE) -C kernel clean
	rm -rf iso_root $(IMAGE_NAME).iso $(IMAGE_NAME).hdd

.PHONY: distclean
distclean: clean
	$(MAKE) -C kernel distclean
	rm -rf limine-binary limine-binary.tar.gz edk2-ovmf-bins edk2-ovmf-bins.tar.gz

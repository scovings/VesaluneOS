# VesaluneOS development instructions

Genesis is the first generation of VesaluneOS. The v0.1.1 reliability milestone
is complete on `develop`. Keep version strings derived from
`kernel/src/core/version.h` and use the full project name in user-facing text.

## Workflow

- Keep `main` stable and use a development branch for new features. Preserve
  working behaviour, keep changes focused, and respect existing local edits.
- Obtain explicit approval before committing, pushing, merging or publishing
  anything, including release tags and images.
- Preserve each existing file's line endings and final-newline convention.
  Inspect them with `git ls-files --eol`. Most subsystem C files and headers
  use CRLF. `kernel/src/main.c`, `kernel/src/memory.c`,
  `kernel/src/memory.h`, the makefiles and the documentation use LF.
- Protect personal information. Keep private contact details, credentials,
  local paths containing usernames and unrelated host data out of source,
  logs, screenshots and release artifacts. Redact reports before sharing.
- Preserve copyright, attribution and licence text in `LICENSE` and
  `licenses/`. Retain required notices when updating dependencies or packaging
  binaries. Both the ISO and HDD include all six notices under `/licenses`
  and strip debug information from the packaged kernel copy.
  `kernel/bin/kernel` retains debug information for local debugging. Follow
  `assets/branding/BRAND.md` when changing project visuals.

## Architecture

- **VesaCore** is the freestanding x86-64 kernel. Limine loads the ELF and
  enters `kmain` in `kernel/src/main.c`. The linker script retains the Limine
  request sections. Boot uses the framebuffer, memory map and higher-half
  direct map (HHDM) responses. It sets up COM1, graphics, GDT and IDT, then
  initializes and checks memory before configuring the interrupt controllers,
  timer and keyboard.
- **Memory** lives in `kernel/src/memory/`. The PMM allocates 4 KiB physical
  frames from usable memory below the 64 GiB physical address limit. HHDM
  provides direct access to mapped physical memory. VMM walks the active
  four-level page tables and maintains a 2 MiB kernel mapping region whose
  last page is reserved for APIC MMIO. The first-fit kernel heap grows by
  mapping PMM frames and coalesces adjacent free blocks.
- **CPU and device support** lives in `kernel/src/arch/x86_64/`. Assembly
  stubs handle descriptor reloads, exceptions and IRQ entry. The PIC is
  remapped to vectors 32–47. The local xAPIC can route legacy PIC interrupts in
  virtual-wire mode. PIT IRQ0 supplies nominal 100 Hz ticks and the PS/2
  keyboard IRQ1 queues scancodes for VesaInput to decode outside the IRQ.
- **VesaGFX**, **VesaCons** and **VesaShell** live in `graphics/`,
  `console/` and `shell/` under `kernel/src/`. Graphics draws to a 32-bit RGB
  framebuffer using a bitmap ASCII font. The console manages cells, colours,
  cursor, wrapping and scrolling. The shell consumes characters and dispatches
  commands from a table. `core/runtime.c` initializes the console and shell,
  enables interrupts, drains keyboard input and idles with `hlt`. COM1 carries
  boot and runtime diagnostics. The framebuffer is the interactive terminal.

## Coding conventions

- Use freestanding GNU C11 and keep architecture-specific assembly and device
  code under `arch/x86_64/` where practical. Preserve the System V AMD64 ABI
  at C/assembly boundaries, including interrupt stack alignment, register
  preservation and the kernel's no-red-zone and no-FPU/SIMD assumptions.
- Follow the surrounding style. Most kernel modules use four spaces, function
  braces on a new line, lowercase snake_case with subsystem prefixes
  (`pmm_`, `vmm_`, `gfx_`, `console_`, `shell_`), uppercase constants and
  `VESA_*_H` header guards. Keep private helpers and state `static` and expose
  shared APIs in their owning headers. Use fixed-width types for hardware
  layouts and `size_t` for object sizes.
- Keep the freestanding `memcpy`, `memmove`, `memset` and `memcmp` symbols
  and their C semantics. The compiler can emit calls to them. Reuse existing
  memory, graphics and logging APIs and preserve page ownership, mapping
  boundaries and rollback on allocation failure.
- Keep IRQ work bounded and preserve the keyboard queue's producer/consumer
  ordering. Do terminal rendering and shell handling in the runtime loop.
- Prioritise intuitive terminal controls and familiar shortcuts. Preserve
  Enter to submit and Backspace to edit without erasing the prompt. Use
  conventional bindings for any added editing features, such as Left/Right
  for movement and Ctrl+L for clearing the display. Keep shell command names
  case-insensitive and preserve argument case. Update help and the README
  when user-visible behaviour changes.

## Build and run

Run these from the project root on Linux or WSL with GNU Make, a suitable
x86-64 compiler and binutils, Git, curl 7.71.0 or newer, tar, gzip and xorriso. Install
`qemu-system-x86_64` for VM testing. First use requires network access for
the pinned Git dependencies and checksum-verified Limine and OVMF archives.
Keep local work out of the generated dependency directories since
`kernel/get-deps` can reset and clean them.

| Command | Result |
| --- | --- |
| `make` | Build the kernel and package `VesaluneOS.iso`. |
| `make kernel` | Build `kernel/bin/kernel` and fetch kernel dependencies as needed. |
| `make kernel TOOLCHAIN=llvm` | Build the kernel with Clang and LLD. |
| `make run` or `make run-uefi` | Boot the ISO with OVMF on QEMU q35. Default memory is 2 GiB and serial output goes to stdio. |
| `make test-uefi` | Run the headless UEFI boot smoke test with Python 3 and QEMU. |
| `make test-framebuffer` | Run the host framebuffer boundary tests with UndefinedBehaviorSanitizer. |
| `make run-bios` | Boot the ISO with QEMU's BIOS. |
| `make debug` | Boot with interrupt and guest error tracing to `qemu-debug.log`. |
| `make debug-gdb` | Start paused with the GDB stub on `127.0.0.1:1234`. Use `kernel/bin/kernel` for symbols. |
| `make all-hdd` | Build `VesaluneOS.hdd`. Requires `sgdisk` and mtools. Use `make run-hdd` or `make run-hdd-uefi` to boot it. |
| `make clean` | Remove generated kernel objects, binaries and disk images. |
| `make distclean` | Also remove downloaded dependencies and build caches. |

## Verification

The repository has boot-time self-tests, automated checks in `tests/` and
manual VM checks. `tests/uefi_smoke.py` checks kernel and runtime initialization,
memory self-tests and increasing uptime within 60 seconds, then stops QEMU.
`tests/framebuffer.c` exercises the production renderer's layout checks,
colour conversion and clipping using a host compiler with UBSan support.

1. Build with `make` and review new diagnostics. Use the default QEMU UEFI
   boot as the baseline. Check COM1 for GDT and IDT verification, PMM, HHDM,
   VMM translation and map/unmap checks, heap checks, entry to the runtime,
   and advancing uptime. Review warnings as well as fatal logs.
2. In the framebuffer terminal, verify that the prompt appears and accepts
   input. Exercise `help`, `version`, `uptime`, `mem`, `heap`, `echo`,
   `clear`, `about`, `input` and `screen`. Check blank and unknown commands,
   mixed-case command names, argument case, Shift and Caps Lock, Backspace
   at an empty prompt, the input length limit, screen clearing and scrolling.
3. Test the affected paths. For interrupt, boot or image changes, also check
   the relevant BIOS or HDD target. For packaging changes, inspect the
   artifact and verify that the required licence notices accompany it.
   Use VM results to describe VM coverage and track physical hardware
   validation separately.
4. Review the diff and check line endings. Record the commands, environment
   and actual outcomes. Clearly mark skipped, blocked and unexecuted checks.
   Never claim an unexecuted test passed. Report defects with evidence and
   distinguish source findings from reproduced failures and roadmap work.

## Upcoming work

1. Introduce structured keyboard events that preserve key identity and
   modifiers. Support keypad Enter and use the event model for familiar Ctrl
   shortcuts, command history and cursor movement.
2. Keep boot reliability and framebuffer safety covered by the automated
   tests. Verify affected VesaShell behaviour when changing the kernel.
3. Track general VMM/MMIO ownership, expanded interrupt-controller support,
   scheduling, userspace, system calls, storage and filesystems as planned
   architectural work.

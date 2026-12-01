<div align="center">

<img src="assets/branding/readme-banner.svg" alt="VesaluneOS">

# VesaluneOS

**Simply Everything.**

An independent, open-source operating system designed
around simplicity, performance and developer freedom.

![Architecture](https://img.shields.io/badge/architecture-x86__64-92D9FF)
![Generation](https://img.shields.io/badge/generation-Genesis-8B83FF)
![Status](https://img.shields.io/badge/status-experimental-orange)

</div>

## About

VesaluneOS is an independently developed operating
system featuring a native x86-64 kernel written in C
and assembly.

Our long-term goal is to create an approachable
operating system that combines an intuitive user
experience with a flexible development environment.

Genesis is the first generation of VesaluneOS,
focused on establishing reliable kernel foundations.

## Current Features

- Native 64-bit kernel
- Physical memory management
- Virtual memory management
- Dynamic kernel heap
- CPU exception handling
- Kernel panic diagnostics
- PIC and local APIC interrupt routing
- Hardware system timer
- PS/2 keyboard support
- Framebuffer graphics
- Printable ASCII font rendering
- Interactive framebuffer console
- Native command interpreter

## System Components

| Component | Description | Status |
|---|---|---|
| VesaCore | Operating system kernel | Development |
| VesaGFX | Graphics rendering | Development |
| VesaInput | Input subsystem | Development |
| VesaCons | Framebuffer console | Development |
| VesaShell | Command interpreter | Development |
| VesaBoot | Native bootloader | Planned |
| Horizon | Desktop environment | Planned |
| VesaluneKit | Application development toolkit | Planned |
| VSFS | Native filesystem | Planned |

## Building

VesaluneOS is currently developed and tested using
Linux, WSL and QEMU.

The build requires a suitable x86-64 compiler,
GNU Make, Git, curl 7.71.0 or newer, xorriso and QEMU.

From the repository root:

```bash
make
```

To build and launch VesaluneOS:

```bash
make run
```

Run the automated UEFI boot smoke test with `make test-uefi`. It uses
Python 3 and headless QEMU to check the serial log for successful kernel
initialisation, memory self-tests and advancing uptime. The guest has up to
60 seconds to pass and QEMU is stopped when the check finishes.

Run `make test-framebuffer` to check framebuffer layout validation, colour
conversion and clipping with a host C compiler that supports
UndefinedBehaviorSanitizer (UBSan). This test runs without QEMU.

The build system obtains the required pinned
dependencies automatically.

### Debian / Ubuntu / WSL prerequisites

```bash
sudo apt update
sudo apt install build-essential git curl xorriso \
    qemu-system-x86 python3 gzip tar
```

An internet connection is required for the initial
build to download the pinned dependencies.

VesaluneOS currently targets the QEMU x86-64 virtual
machine with UEFI firmware.

## VesaShell

The following commands are currently available:

| Command | Description |
|---|---|
| help | List available commands |
| version | Display system version |
| uptime | Display system uptime |
| mem | Display physical memory statistics |
| heap | Display kernel heap statistics |
| echo | Print text |
| clear | Clear the console |
| about | Display project information |
| input | Display keyboard statistics |
| screen | Display framebuffer information |

## Development Roadmap

### Genesis

- [x] Kernel initialization
- [x] Graphics rendering
- [x] Exception handling
- [x] Physical memory management
- [x] Virtual memory management
- [x] Kernel heap
- [x] Hardware interrupts
- [x] Keyboard input
- [x] Interactive console
- [x] Command interpreter
- [ ] Task scheduling
- [ ] Userspace execution
- [ ] System calls
- [ ] Storage drivers
- [ ] Filesystem support
- [ ] Graphical desktop

## Project Status

VesaluneOS is experimental software.

It is not currently intended for daily use or
production environments. Physical hardware support
has not been validated.

Testing inside a virtual machine is recommended.

## Licensing

See LICENSE for the project licence.

Third-party licence notices are available in the
licenses directory.

VesaluneOS currently uses the Limine bootloader
and was initially developed from the Limine
x86-64 C template.

## Philosophy

Simplicity for users.

Freedom for developers.

**Simply Everything.**
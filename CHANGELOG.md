# Changelog

## VesaluneOS Genesis v0.1.1

- Added bounded retries for Limine and OVMF downloads, including HTTP 618
  failures. Archives are verified before promotion, and failed transfers
  leave the existing dependency cache intact.
- Brought HDD packaging in line with ISO packaging. Both images carry six
  licence notices and a stripped kernel copy. The local kernel retains debug
  information.
- Made the COM1 failure warning visible in the framebuffer console after
  console initialization.
- Validated framebuffer dimensions, pitch and RGB masks, and hardened
  rectangle clipping and pixel indexing against overflow.
- Added the headless UEFI boot smoke test and host framebuffer boundary tests.

## VesaluneOS Genesis v0.1.0

- First public Genesis release with the freestanding x86-64 VesaCore kernel
  and Limine boot support.
- Included physical and virtual memory management, a dynamic kernel heap,
  CPU exception handling and panic diagnostics.
- Provided PIC and local APIC interrupt routing, a hardware timer, PS/2
  keyboard input, framebuffer graphics, VesaCons and VesaShell.

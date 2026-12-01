"""Check the serial output of a headless VesaluneOS UEFI boot."""

from pathlib import Path
import re
import signal
import subprocess
import sys
import tempfile
import time


BOOT_TIMEOUT = 60
REQUIRED_MESSAGES = (
    b"[Boot] Limine protocol validated",
    b"[CPU] Kernel segment registers verified",
    b"[CPU] Interrupt Descriptor Table loaded",
    b"[PMM] Allocator self-test passed",
    b"[HHDM] Physical memory read-write test passed",
    b"[VMM] Address translation test passed",
    b"[VMM] Virtual mapping self-test passed",
    b"[Heap] Kernel heap self-test passed",
    b"[Kernel] Boot sequence completed",
    b"[Console] Framebuffer console initialized",
    b"[Shell] VesaShell initialized",
    b"[Runtime] Hardware interrupts enabled",
)
UPTIME = re.compile(rb"^\[TIME \] Uptime: ([0-9]+) seconds\r?$", re.MULTILINE)


def check_boot(qemu, log_path):
    deadline = time.monotonic() + BOOT_TIMEOUT
    while True:
        log = log_path.read_bytes()
        missing = [message for message in REQUIRED_MESSAGES if message not in log]
        uptime = [int(value) for value in UPTIME.findall(log)]

        if b"[FATAL]" in log or b"[ERROR]" in log:
            return "The guest reported a fatal error or an initialization error."
        if qemu.poll() is not None:
            return f"QEMU exited before verification with status {qemu.returncode}."
        if not missing and len(uptime) >= 2 and uptime[-1] > uptime[-2] > 0:
            print(f"Boot passed. Guest uptime advanced from {uptime[-2]} to {uptime[-1]} seconds.")
            return None
        if time.monotonic() >= deadline:
            missing_text = ", ".join(message.decode() for message in missing)
            return (f"Timed out after {BOOT_TIMEOUT} seconds. "
                    f"Missing messages: {missing_text or 'none'}. Uptime samples: {uptime}.")

        time.sleep(0.25)


def stop_qemu(qemu):
    if qemu.poll() is None:
        qemu.terminate()
        try:
            qemu.wait(timeout=3)
        except subprocess.TimeoutExpired:
            qemu.kill()
            qemu.wait()


def handle_termination(signum, _frame):
    raise SystemExit(128 + signum)


def main(command):
    if not command:
        print("Usage: python3 tests/uefi_smoke.py QEMU [ARGS...]", file=sys.stderr)
        return 2

    signal.signal(signal.SIGTERM, handle_termination)
    with tempfile.TemporaryDirectory(prefix="vesalune-uefi-") as directory:
        log_path = Path(directory) / "serial.log"
        with log_path.open("wb") as output:
            try:
                qemu = subprocess.Popen(command, stdin=subprocess.DEVNULL,
                                        stdout=output, stderr=subprocess.STDOUT)
            except OSError as error:
                print(f"Could not start QEMU: {error}", file=sys.stderr)
                return 1

            try:
                failure = check_boot(qemu, log_path)
            finally:
                stop_qemu(qemu)

        if failure:
            print(failure, file=sys.stderr)
            print(log_path.read_text(errors="replace"), file=sys.stderr)
            return 1

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

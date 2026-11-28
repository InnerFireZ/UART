# Cardputer Zero device check

Checked 2026-11-28 over the device owner's SSH connection. No OS security
settings, package pins, services or lock files were changed.

## Controls update installed: 0.2.0

The device was upgraded from 0.1.0 to **0.2.0** after host core/UI tests passed.
The package plan changed only `cardputer-uart`; no serial connection or capture
was active when updating. The existing configuration format was preserved.

- `dpkg-query`: `0.2.0 install ok installed`.
- Package SHA-256:
  `04a3573a51c9528c560ca3ab3dcf6a08aa4355a4a6f93a2c86ccfcf16a785a30`.
- Installed executable SHA-256:
  `654737f2329f86b3d521d6b1fc00544ec1d220182d2e404ae8d039c2d83fc316`.
- The on-device executable reports the new 4–8 controls in `--help`.
- Gh0st retains the new combined copyright file under its slim-doc rules.
- Header and Grove power outputs both read **0/off** before and after the
  update. No actual power output was enabled for testing.

APT printed its standard local-file acquisition notice because `_apt` cannot
traverse the user's private Downloads directory. Installation succeeded as
root; this notice is separate from Gh0st's application runtime sandbox.

Reopen UART to see the updated controls. The tests cover simulated power
switches; electrical output measurement and wired UART traffic remain pending.

## Original 0.1.0 investigation

## UART installation and launch

- Device: ARM64 Debian 13 with **Gh0st OS 0.5.0**, package build
  `0.5.0+20261127162910.d311880`.
- `dpkg-query` reports `cardputer-uart 0.1.0 install ok installed`.
- The dpkg log records successful installation/configuration at 11:45:20 EET.
- `dpkg --audit` returns no incomplete package operations.
- The downloaded package's SHA-256 matches the delivered artifact:
  `939508aecdf4fd61c567c20bf0bbb4c7fad0a5d1135ce7a4ace081e1d523a633`.
- The installed executable matches the executable inside that package:
  `5133be5051edb051ecb4be1127f7b9bf75056758a6486f354fd6f56d0ff16f91`.
- `/usr/bin/uart --help` works on the device. The actual app was observed
  running under Gh0st, with `/dev/fb0` and `/dev/input/event4` open. The owner
  confirmed the interface was visible.

**OFFLINE is the disconnected-port state.** Ctrl+O opens the configured serial
port. ONLINE confirms the tty opened; it does not detect a connected target.
Target communication still requires correct 3.3 V TTL TX/RX/GND wiring and
matching serial parameters.

## Lock and other messages

A RaspyJack first-boot provisioning service was running during investigation.
It installs extra packages and builds tools. It finished at 11:49:15 EET.
Afterwards `fuser` found no holder of the dpkg/frontend/archive lock files.
The original error's PID was not supplied, so its exact lock holder cannot be
proved retrospectively; the concurrent provisioning is a likely explanation.

RaspyJack's own status is **partial**: extra packages, Kismet, PyBoy and Ragnar
failed, while dump1090 completed. Those failures are independent of UART's
successful installation. Its script says it retries unfinished steps at boot.
No attempt was made to bypass Gh0st package policy or repair unrelated tools.

This image deliberately excludes documentation/man pages through
`/etc/dpkg/dpkg.cfg.d/50gh0st-excludes`. That explains the missing documentation
reported by `dpkg --verify`; the runtime executable matches the package.
The SSH login also reported an unavailable `en_US.UTF-8` locale; the device
provides C/C.utf8. Diagnostic commands used a supported locale without changing
the device's persistent locale configuration.

## Runtime isolation: observed

While the owner had UART open, the process tree was:

```text
gh0st shell -> bwrap -> bwrap -> sh -> uart
```

The UART process had:

- UID/GID 1000; no effective or bounding capabilities.
- `NoNewPrivs: 1`.
- Distinct user, mount, PID and IPC namespaces from the launcher.
- The same network namespace as the launcher: network access was enabled.
- Empty sandbox mounts over `.ssh` and `.gnupg`, and protected cgroup/runtime
  paths. No secret file contents were read.
- `/dev/ttyS0` and `grove_fun/brightness` visible inside the sandbox. `/dev` and
  `/sys` remain accessible according to the device user's normal permissions.

AppArmor is disabled and this process reported `Seccomp: 0`; those facts do
not negate the observed Bubblewrap namespace/mount isolation.

## Before installation versus after launch

The [Gh0st store documentation at the installed revision](https://github.com/therezor/CardPuterZeroOS/blob/d311880/docs/store.md)
describes a signed catalog, SHA-256/size checks, dependency simulation and flags
for installer scripts, system paths, services and root-requiring apps.
The installed store service runs its package job as root.

This is **not a sandboxed trial execution before installation**. Normal Debian
maintainer scripts can run as root. Manual local `sudo apt install ./file.deb`
does not go through the store catalog's screening. UART's control archive
contains only `control`: no preinst/postinst/prerm/postrm scripts.

The [isolation documentation](https://github.com/therezor/CardPuterZeroOS/blob/d311880/docs/isolation.md)
explains that manually installed apps receive the launcher sandbox too.
Selected privileged/built-in apps, root-requiring entries and apps whose owner
disables isolation can run outside it. Most home data remains writable; this
is not a private copy of the entire filesystem per app. Network, camera and
microphone are enabled by default until revoked in Settings > Apps.

For UART, Isolation can stay on; network, camera and microphone are unnecessary
for its serial functionality and can be disabled in the device's app settings.
No such settings were changed during this check.

## Limits

No wired UART loopback, target shell session, baud-accuracy measurement,
electrical test or sandbox-escape test was performed. No claim of a complete
OS security audit is made. The remaining functional check is a 3.3 V TTL
loopback or connection to the owner's intended target.

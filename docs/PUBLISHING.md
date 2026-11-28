# Publish later

The source, ARM64 build, package layout, icon and actual 320×170 simulator
screenshots are prepared. Publishing this source repository does not submit
the app to the store; that remains a separate step.

1. Complete the real-device checks in [TESTING.md](TESTING.md), including a
   3.3 V UART loopback and shell session. Record a short video showing the
   working app and hold-Esc returning to APPLaunch. The store's first-release
   review requires real-device video.
2. Keep the public source at `https://github.com/InnerFireZ/UART` aligned with
   the release being submitted. Update `store.source_repo` if the repository
   ever changes. Keep package metadata and version aligned.
3. Verify the store title `UART` and proposed share code `UART` are available.
   Both may need changing if another developer has already claimed them.
4. Check the Debian maintainer contact. The package script defaults to the
   GitHub-style no-reply address `InnerFireZ@users.noreply.github.com` inferred
   from the supplied username; it has not been confirmed as the user's contact.
   Override with `--maintainer 'Your Name <your-address>'` when packaging if needed.
5. Build the release using README commands or the included GitHub Actions
   workflow. Install the resulting `.deb` on a device and repeat the key checks.
6. Use the current [official AppBuilder](https://github.com/CardputerZero/AppBuilder)
   `czdev` CLI, from this project root:

   ```sh
   /path/to/AppBuilder/czdev login
   /path/to/AppBuilder/czdev publish --deb dist/cardputer-uart_0.2.4_arm64.deb
   ```

   This uploads a release artifact and opens a publishing PR. Add the real-device
   video to the PR and wait for review. These external actions were not performed.

The screenshots included here show genuine LVGL rendering with sample serial
data; they do not prove electrical functionality. No camera/network/service
permissions are requested. `additional_hardware` is true because the app uses
external UART hardware.

# Desktop and device responsibility

Kaarne is optional. The OS supplies Linux kernel interfaces, systemd/logind,
the selected network stack and authorization. The desktop owns generic UI
and session policy. Board-specific interfaces must not become a Kaarne
runtime dependency.

- `pb626-display-settings`: E Ink grayscale profile, fast waveform, depth,
  tone, gamma and supported preview/mixed modes. It runs independently of
  the desktop, opens only that page, uses the existing validated admin
  commands, and exits without leaving a service.
- `pb626-device-settings`: board input, USB file transfer, power indicator,
  board safety/maintenance and universal settings not yet migrated.
- `pb626-control-center`: complete fallback for Matchbox, rescue or an
  older Kaarne release. Hidden from the Kaarne application catalogue; still
  executable explicitly. No existing configuration files are discarded.
- The generic Kaarne display and network pages replace duplicate light and
  Wi-Fi controls when the shell advertises both features.
- USB tethering is an optional generic status/on/off provider, using the
  existing systemd units and doas authorization. No new service is installed.
  A pending operation is not confirmation. File transfer and sharing must not
  silently interrupt each other; the adapter rejects sharing while MTP is active.

The shared Tcl implementation avoids duplicating UI source or packaging Tk
again. Its display-only mode does not query unrelated power/network settings.
The E Ink renderer remains usable without Kaarne; no renderer protocol or
waveform safety gate was changed.

Still to migrate: full multi-stage inactivity policy, system time/timezone,
storage mounting, hostname, CPU policy where supported, and network selection
UI (currently the existing on-demand chooser). Keep legacy controls until
their replacements are complete and physically tested.

Until Kaarne can select the Linux memory-sleep mode, the device app keeps an explicit deep-sleep action. The USB file-transfer toggle uses separate MTP-only start/stop operations, so turning off file transfer does not stop tethering.

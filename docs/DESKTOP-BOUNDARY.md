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

Kaarne builds advertising sleep-mode-v1 receive KAARNE_SLEEP_MODE_CONTROL=1. The shell discovers the supported Linux mem_sleep modes and requests the selected mode through the adapter. The adapter maps explicit requests to the existing sleep-now/sleep-idle transaction, retaining USB checks, inhibitor checks and scanout preparation. The board-only settings app hides the redundant manual deep-sleep action only with the negotiated feature; the complete rescue UI retains both actions. This does not change the default mode of systemctl suspend or the legacy renderer's staged policy. The USB file-transfer toggle uses separate MTP-only start/stop operations, so turning off file transfer does not stop tethering.

The optional transient-light capability (`KAARNE_IDLE_LIGHT_CONTROL=1`, negotiated via `idle-dim-v1`) adds `light-dim REDUCTION_PERCENT` and `light-undim`. These operations never change the persisted frontlight level or on/off state. A volatile marker survives a desktop crash; the new desktop asks for an idempotent restore at startup, and explicit user light changes or successful board restoration clear the marker. Restore respects the existing lock indicator. The legacy renderer's own idle-light operation is unchanged and must not run alongside the desktop policy.

The desktop's optional automatic power-off capability (`idle-poweroff-v1`) delegates `poweroff-idle` to the existing privileged `idle-poweroff` action. Its checks for discharge, USB, network policy and systemd inhibitors are retained. The X11 blank stage is implemented by the desktop, not by a device-specific renderer command. Neither changes the default policy owner: RTC escalation is still a prerequisite for the full handoff.

The explicit idle ownership switch now requires the complete set of awake-time stage capabilities and refuses to discard an existing RTC-dependent sequence. Manual deep-sleep resume qualification does not establish PCF8563 alarm wake. No automatic migration or default-owner change is performed.

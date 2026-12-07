# Reader interface

## Settings

| Section | Contents |
| --- | --- |
| Network | Wi-Fi, saved networks, MAC, adapter, SSH |
| Power & Battery | Sleep, charging, battery protection, USB wake, shutdown schedule, LED, CPU |
| Display | Frontlight, E Ink profiles, refresh, DPI |
| USB | Charge, ACM, MTP, tether, HID |
| Interface | Theme, font, home, widgets, panels, lock |
| Input | Language, keyboard, gestures, physical keys |
| System | Apps, storage, clock, identity, diagnostics, about, actions |

## Shutter

Tap controls to toggle or open their destination. Hold Wi-Fi/Network for network settings, frontlight/refresh for Display, Power/Bypass/Caffeine for power settings, Home for desktop settings, Applications for catalog settings, Windows for tabs, Keyboard for keyboard settings.
Brightness remains on the shutter when space permits. Outside taps close it without reaching the underlying application.

## Interaction and rendering

- Native lists use inset one-pixel separators and usually 64px touch targets. Pages adapt to portrait/landscape and available work area.
- Navigation uses equal touch targets, centered symbols and a high-contrast active marker.
- Shutter tiles redraw on changed state or geometry; full redraw is reserved for new layout, exposure or theme.
- Immediate preferences save on change; transactional forms use Apply. Destructive actions retain confirmation.
- E Ink: DU targets black/white; A2 is fast binary-to-binary; DU4 targets four gray levels. CIE L* is perceptual lightness. See [waveform limits](EINK.md#factory-waveform-14-temperatures--6-modes).

## Wi-Fi

Networks are sorted by measured RSSI; the active network remains visible. Open/PSK networks are supported directly, enterprise networks need an iwd profile. IP, MAC and SSH policy are per network; a separate global SSH switch and short fail-closed firewall lease control access.

See [Kaarne](kaarne.md) for implementation and [hardware acceptance](HARDWARE-QUALIFICATION.md) for physical checks.

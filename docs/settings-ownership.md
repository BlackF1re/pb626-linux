# Settings ownership

Kaarne UI owns only session/UI preferences and general Linux APIs. The
distribution owns USB gadget mode transitions, battery-discharge protection
and authorization. The optional pb626-settings package contains the UI
entry points; the privileged implementation remains in the runtime package.
They reuse the installed Kaarne control layer when available, but Kaarne
is not a required platform runtime.

Charge-only unbinds the gadget; a fresh boot restores the default serial
console. All mode switches disconnect current USB data sessions, require
confirmation in the UI and must be verified on physical hardware. The
existing USB and battery provider variables remain for compatibility with
the pinned older Kaarne revision; do not update the revision pin until
the two branches have passed CI and hardware qualification.

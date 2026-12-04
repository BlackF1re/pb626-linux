# Settings ownership

The reader image builds a specialized Kaarne from the revision in
`scripts/kaarne-revision`. The distribution owns the complete adapted
[source page list](../display/kaarne/settings-pages.inc) and
[settings backend](../display/kaarne/settings-backend.c). The build replaces
those two upstream source files before compiling. There are no installed
page manifests, extension descriptors, settings providers or module hooks.
All nine PocketBook pages and ordinary Kaarne pages are fixed C code in
one interface. When updating the pinned revision, review the two adapted
files against upstream.

The existing disposable Kaarne worker reads state and executes actions
without blocking the shell. Its responses contain only values or dynamic
choices for fixed fields. Board writes exec `/usr/bin/doas -n` directly
against the validated `/usr/libexec/pb626/button-actions/control` controller;
no arbitrary commands are allowed. Package removal is separately
authorized by `pb626-package-admin`, not by the UI. The package inventory
helper does not describe UI pages.

Critical battery protection, driver behavior and sleep barriers remain
OS policy, independent of Kaarne. Use a physical touch-power binding before
switching the touch controller off. USB/network disconnection, SSH changes,
touchscreen power changes and package removal retain explicit confirmation.
E Ink settings are saved before the restart dialog; Cancel retains them
for the next desktop start. Wi-Fi adapter selection reads state only.
Saved Wi-Fi profiles use iwd's known-network API; the root controller
validates edits and prevents changes while tethering.

Tests cover the fixed page list, state readback and exact privileged argv
construction without invoking root. Physical device behavior still needs
hardware qualification. No additional resident service or GUI is installed.

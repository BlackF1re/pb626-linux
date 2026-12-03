# Settings ownership

Kaarne renders every settings page. This distribution supplies [the manifest](../display/pb626-settings.tsv), installed as /usr/share/pb626/kaarne-settings.tsv, and [the unprivileged provider](../display/pb626-settings-provider), registered by `/usr/share/kaarne/providers.d/pb626.conf`. Only privileged operations go through `/usr/libexec/pb626/desktop-platform`. The protocol and example are documented in [Kaarne's provider guide](https://github.com/BlackF1re/kaarne/blob/main/docs/settings-provider.md).

Edit the TSV to change menus, icons, labels and controls. Add matching read/write/invoke cases to the provider. For a new privileged operation, add an explicit operation to boot/debian/button-actions/catalog.tsv and the validated root controller; never pass arbitrary commands. Package removal is separately authorized by pb626-package-admin, not by the UI. The provider never opens a window.

Build/test scripts may use Python on the host, but installed settings and resume diagnostics do not. Package management removes only the selected application package (dpkg checks dependencies).

`tk` is currently required only by the standalone MuPDF document chooser (`pb626-open-document`), not by Kaarne or its settings. The document chooser is not a Settings Provider. Use a physical touch-power binding before switching the touch controller off.

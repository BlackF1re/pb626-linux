# Banner sources

The ready-to-use animation is [banner.webp](../banner.webp). These sources
are kept for optional manual edits; no firmware or CI build uses them.

To rebuild on Linux, install the Python dependencies in `requirements.txt`,
a C compiler, Cairo, Pillow with WebP support, and Noto Sans Mono, Lato and
Inter fonts at the paths used in the scripts. VTK needs offscreen rendering.
Run `bash build.sh` from this directory; output may vary with library versions.

The model is a visual reconstruction, not factory CAD. The E Ink reference
code is adapted from the [display sources](../../../display) (GPL-2.0-or-later).
Debian spiral: [Font Awesome Free 6.7.2](https://fontawesome.com/license/free),
Fonticons, Inc., CC BY 4.0; Debian trademark belongs to its owner.

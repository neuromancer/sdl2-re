The Slint controls, controller diagrams, calibration interface, SDL device reader,
keyboard naming and platform build settings are adapted from neuromancer/wc1-re,
revision cb2aed3cce786b707344cd3d629773f86d21e58f, under GPL-3.0.
The platform-specific HID axis descriptions and SDL2 dependency build follow the
same source. [Original launcher](https://github.com/neuromancer/wc1-re/tree/cb2aed3cce786b707344cd3d629773f86d21e58f/src/port/launcher)

The MT-32 music selector, ROM-folder picker and machine preference order follow
wc1-re revision f9aaf5dcceeb64af589165fd5f22edadf24bb80e. Munt's libmt32emu
2.8.6 identifies the ROMs and emulates the synthesizer under LGPL-2.1-or-later.
[wc1-re MT-32 support](https://github.com/neuromancer/wc1-re/blob/f9aaf5dcceeb64af589165fd5f22edadf24bb80e/src/port/audio/mt32.c)

The platform input, event, graphics and screenshot helpers and the configurable
launcher controls also incorporate GPL-3.0 code from [wc2-re](https://github.com/neuromancer/wc2-re).
The PNG writer uses [stb_image_write](third_party/stb/README.md) under its accompanying license.

Slint 1.18.1 is linked under GPL-3.0. Native File Dialog Extended 1.3.0 uses
the zlib license in packaging/NFD-LICENSE.txt. SC Controller artwork uses CC0.
Valve supplied the Steam Deck wireframes. Sources and terms for each set of
images accompany them in third_party.

# air/OS Mobile Kit

`MobileKit.h` is Mobile Kit version 3 from the air/OS Haiku fork, distributed
under the MIT license. It is header-only. Weather carries this copy so the
ARM64 cross-build, whose sysroot predates Mobile Kit, compiles the same touch
layout as a native air/OS build. The Makefile puts this directory ahead of the
system headers, so every build uses the pinned version.

[Upstream header at 1b43406](https://github.com/airos-works/haiku/blob/1b434062978aed74ffa79a062faaf4d28b8966b5/headers/os/MobileKit.h)

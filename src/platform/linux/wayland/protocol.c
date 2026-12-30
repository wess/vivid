#if defined(__linux__) && defined(VV_WAYLAND)
/* The interfaces of the protocols that Vivid uses, each generated once. */
#include "xdg.inc"
#include "activation.inc"
#include "decoration.inc"
#include "foreign.inc"
#include "output.inc"
#include "primary.inc"
#include "textinput.inc"
#include "viewport.inc"
#if defined(VV_FRACTION)
#include "fraction.inc"
#endif
#if defined(VV_SHAPE)
#include "tablet.inc"
#include "shape.inc"
#endif
#else
typedef int vivid_wayland_protocol_unused;
#endif

#ifndef VIVID_LINUX_IMAGE_H
#define VIVID_LINUX_IMAGE_H

#include "../../internal.h"

/* Straight RGBA. The caller frees it. */
uint8_t *linux_png(unsigned w, unsigned h, const uint8_t *rgba, size_t *bytes);

#endif

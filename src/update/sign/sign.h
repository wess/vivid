#ifndef VV_SIGN_H
#define VV_SIGN_H

#include "../../internal.h"

void vv_hash512(const void *const *parts, const size_t *bytes, unsigned count, uint8_t out[64]);
bool vv_verify(const uint8_t signature[64], const void *data, size_t bytes, const uint8_t key[32]);

#endif

#ifndef TIE_QUICKSAVE_FILE_H
#define TIE_QUICKSAVE_FILE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { TIE_QUICKSAVE_HEADER_SIZE = 32, TIE_QUICKSAVE_MAX_SIZE = 16 * 1024 * 1024 };
uint32_t TieQuicksave_Hash(const void* data, size_t size);
bool TieQuicksave_Pack(const void* payload, size_t size, uint32_t layout, uint8_t** out, size_t* out_size);
bool TieQuicksave_Unpack(const void* file, size_t size, uint32_t layout, const uint8_t** payload,
						 size_t* payload_size);
#endif

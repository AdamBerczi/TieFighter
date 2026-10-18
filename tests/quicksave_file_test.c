#include "tie_runtime/storage/quicksave_file.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
	uint8_t state[256];
	for (size_t i = 0; i < sizeof state; ++i)
		state[i] = (uint8_t)i;
	uint8_t* file = NULL;
	size_t size = 0, decoded_size = 0;
	const uint8_t* decoded = NULL;
	assert(TieQuicksave_Pack(state, sizeof state, 0x12345678, &file, &size));
	assert(TieQuicksave_Unpack(file, size, 0x12345678, &decoded, &decoded_size));
	assert(decoded_size == sizeof state && !memcmp(decoded, state, sizeof state));
	assert(!TieQuicksave_Unpack(file, size, 1, &decoded, &decoded_size));
	for (size_t len = 0; len < size; ++len)
		assert(!TieQuicksave_Unpack(file, len, 0x12345678, &decoded, &decoded_size));
	for (size_t i = 0; i < size; ++i) {
		file[i] ^= 1;
		assert(!TieQuicksave_Unpack(file, size, 0x12345678, &decoded, &decoded_size));
		file[i] ^= 1;
	}
	assert(!TieQuicksave_Unpack(file, size + 1, 0x12345678, &decoded, &decoded_size));
	assert(!TieQuicksave_Pack(state, TIE_QUICKSAVE_MAX_SIZE, 0, &file, &size));
	assert(!TieQuicksave_Pack(NULL, 10, 0, &file, &size));
	free(file);
	puts("PASS: quicksave envelope, exact lengths, layout/version and checksum validation");
}

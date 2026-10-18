#include "tie_runtime/storage/quicksave_file.h"
#include "util/binio.h"
#include <stdlib.h>
#include <string.h>

/* CRC32 protects the complete header (apart from the CRC field) and payload.
 * This is corruption detection, not authentication of downloaded save files. */
uint32_t TieQuicksave_Hash(const void* data, size_t size) {
	const uint8_t* bytes = data;
	uint32_t crc = UINT32_MAX;
	for (size_t i = 0; i < size; ++i) {
		crc ^= bytes[i];
		for (int bit = 0; bit < 8; ++bit)
			crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
	}
	return ~crc;
}

bool TieQuicksave_Pack(const void* payload, size_t size, uint32_t layout, uint8_t** out, size_t* out_size) {
	if (!payload || !size || size > TIE_QUICKSAVE_MAX_SIZE - TIE_QUICKSAVE_HEADER_SIZE || !out || !out_size)
		return false;
	uint8_t* bytes = calloc(1, size + TIE_QUICKSAVE_HEADER_SIZE);
	if (!bytes)
		return false;
	memcpy(bytes, "OTQS", 4);
	bw_u32le(bytes + 4, 1); /* save format version, independent of replay format */
	bw_u32le(bytes + 8, TIE_QUICKSAVE_HEADER_SIZE);
	bw_u32le(bytes + 12, (uint32_t)size);
	bw_u32le(bytes + 16, layout);
	memcpy(bytes + TIE_QUICKSAVE_HEADER_SIZE, payload, size);
	bw_u32le(bytes + 24, TieQuicksave_Hash(bytes, 20));
	/* Header checksum is itself covered by the payload checksum. */
	bw_u32le(bytes + 20, TieQuicksave_Hash(bytes + 24, size + TIE_QUICKSAVE_HEADER_SIZE - 24));
	*out = bytes;
	*out_size = size + TIE_QUICKSAVE_HEADER_SIZE;
	return true;
}

bool TieQuicksave_Unpack(const void* file, size_t size, uint32_t layout, const uint8_t** payload,
						 size_t* payload_size) {
	const uint8_t* bytes = file;
	if (!bytes || !payload || !payload_size || size < TIE_QUICKSAVE_HEADER_SIZE ||
		size > TIE_QUICKSAVE_MAX_SIZE || memcmp(bytes, "OTQS", 4) || br_u32le(bytes + 4) != 1 ||
		br_u32le(bytes + 8) != TIE_QUICKSAVE_HEADER_SIZE ||
		br_u32le(bytes + 12) != size - TIE_QUICKSAVE_HEADER_SIZE || br_u32le(bytes + 16) != layout ||
		br_u32le(bytes + 24) != TieQuicksave_Hash(bytes, 20) ||
		br_u32le(bytes + 20) != TieQuicksave_Hash(bytes + 24, size - 24))
		return false;
	*payload = bytes + TIE_QUICKSAVE_HEADER_SIZE;
	*payload_size = size - TIE_QUICKSAVE_HEADER_SIZE;
	return true;
}

#ifndef FALLOUT_PLIB_DB_LZSS_H_
#define FALLOUT_PLIB_DB_LZSS_H_

#include <stdio.h>

namespace fallout {

// PT-BR: never writes more than `size` bytes to `dest`. Returns -1 when the file
// cannot be read or its data does not fit.
int lzss_decode_to_buf(FILE* in, unsigned char* dest, unsigned int length, unsigned int size);
void lzss_decode_to_file(FILE* in, FILE* out, unsigned int length);

} // namespace fallout

#endif /* FALLOUT_PLIB_DB_LZSS_H_ */

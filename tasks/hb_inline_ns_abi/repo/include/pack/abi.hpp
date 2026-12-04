#pragma once

// Decides which version of pack is the inline namespace in the translation
// unit that includes this header. The rules are in include/pack/pack.hpp.
#if defined(PACK_ABI_VERSION) && PACK_ABI_VERSION == 1
#define PACK_V1_INLINE inline
#define PACK_V2_INLINE
#else
#define PACK_V1_INLINE
#define PACK_V2_INLINE inline
#endif

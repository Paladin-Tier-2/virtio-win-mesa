/* SPDX-License-Identifier: MPL-2.0 */
#include <stdio.h>
#include "yttrium_venus2_shared_caps.h"

#define CHECK(expr) do { \
   if (!(expr)) { \
      fprintf(stderr, "FAIL: %s\n", #expr); \
      return 1; \
   } \
} while (0)

int
main(void)
{
   const struct yttrium_shared_format format = {
      .modifier = UINT64_C(0x100000001), .planes = 2,
      .version = 4, .format = 44, .views = {44, 50},
      .usage = 7, .flags = 8, .handle_types = 512,
   };
   struct yttrium_shared_caps caps = {0};
   CHECK(!yttrium_shared_caps_match(&caps, &format, 256, 256));
   caps.format = format;
   caps.max_width = 4096;
   caps.max_height = 2048;
   CHECK(yttrium_shared_caps_match(&caps, &format, 4096, 2048));
   CHECK(yttrium_shared_caps_match(&caps, &format, 128, 128));
   CHECK(!yttrium_shared_caps_match(&caps, &format, 0, 256));
   CHECK(!yttrium_shared_caps_match(&caps, &format, 256, 0));
   CHECK(!yttrium_shared_caps_match(&caps, &format, 4097, 256));
   CHECK(!yttrium_shared_caps_match(&caps, &format, 256, 2049));

#define CHECK_MISS(field, value) do { \
   struct yttrium_shared_format other = format; \
   other.field = value; \
   CHECK(!yttrium_shared_caps_match(&caps, &other, 256, 256)); \
} while (0)
   CHECK_MISS(modifier, 1);
   CHECK_MISS(planes, 1);
   CHECK_MISS(version, 2);
   CHECK_MISS(format, 37);
   CHECK_MISS(views[0], 37);
   CHECK_MISS(views[1], 0);
   CHECK_MISS(usage, 3);
   CHECK_MISS(flags, 0);
   CHECK_MISS(handle_types, 1);
   return 0;
}

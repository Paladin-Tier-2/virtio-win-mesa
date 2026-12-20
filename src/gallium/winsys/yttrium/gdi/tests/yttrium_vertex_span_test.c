/*
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include <stdio.h>

#include "yttrium_vertex_span.h"

static unsigned failures;

static void
expect(bool condition, const char *description)
{
   if (condition)
      return;

   fprintf(stderr, "FAIL: %s\n", description);
   failures++;
}

int
main(void)
{
   uint64_t size = 0;

   /* Direct2D DrawInk sliding-window layout: stride=16, binding_span=28 */
   expect(yttrium_pipeline_vertex_upload_size(1, 16, 28, &size) && size == 28,
          "single sliding-window instance spans 28 bytes");
   expect(yttrium_pipeline_vertex_upload_size(3, 16, 28, &size) && size == 60,
          "3 sliding-window instances span (3 - 1) * 16 + 28 bytes");
   expect(yttrium_pipeline_vertex_upload_size(128, 16, 28, &size) && size == 2060,
          "128 sliding-window instances span 2060 bytes");

   /* Tightly packed and padded layouts */
   expect(yttrium_pipeline_vertex_upload_size(10, 24, 24, &size) && size == 240,
          "tightly packed layout matches count * stride");
   expect(yttrium_pipeline_vertex_upload_size(10, 32, 12, &size) && size == 320,
          "padded layout preserves full stride tail");
   expect(yttrium_pipeline_vertex_upload_size(10, 16, 0, &size) && size == 160,
          "zero binding span falls back to stride");

   /* Zero-stride constant bindings and zero-count edges */
   expect(yttrium_pipeline_vertex_upload_size(5, 0, 16, &size) && size == 16,
          "zero stride uses binding span");
   expect(!yttrium_pipeline_vertex_upload_size(5, 0, 0, &size),
          "zero stride and zero span fails");
   expect(yttrium_pipeline_vertex_upload_size(0, 16, 28, &size) && size == 0,
          "zero count yields zero bytes");
   expect(!yttrium_pipeline_vertex_upload_size(1, 16, 28, NULL),
          "null output pointer fails");

   /* Overflow guards */
   expect(!yttrium_pipeline_vertex_upload_size(UINT64_MAX, 16, 28, &size),
          "UINT64_MAX count overflows cleanly");
   expect(!yttrium_pipeline_vertex_upload_size((UINT64_MAX / 16) + 2, 16, 28, &size),
          "near-limit count overflows cleanly");

   if (failures) {
      fprintf(stderr, "%u vertex span test(s) failed\n", failures);
      return 1;
   }
   return 0;
}

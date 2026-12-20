/*
 * SPDX-License-Identifier: MIT
 */

#ifndef YTTRIUM_VERTEX_SPAN_H
#define YTTRIUM_VERTEX_SPAN_H

#include <stdbool.h>
#include <stdint.h>

/* Sliding-window vertex layouts (e.g. Direct2D DrawInk) place attributes at
 * offsets >= binding->stride, so count elements touch
 * (count - 1) * stride + max(stride, binding_span) bytes rather than
 * count * stride.
 */
static inline bool
yttrium_pipeline_vertex_upload_size(uint64_t count,
                                    uint32_t stride,
                                    uint32_t binding_span,
                                    uint64_t *out_size)
{
   if (!out_size)
      return false;
   if (!count) {
      *out_size = 0;
      return true;
   }
   if (!stride) {
      if (!binding_span)
         return false;
      *out_size = binding_span;
      return true;
   }

   const uint64_t tail =
      stride > binding_span ? (uint64_t)stride : (uint64_t)binding_span;
   if (count - 1 > (UINT64_MAX - tail) / stride)
      return false;

   *out_size = (count - 1) * stride + tail;
   return true;
}

#endif

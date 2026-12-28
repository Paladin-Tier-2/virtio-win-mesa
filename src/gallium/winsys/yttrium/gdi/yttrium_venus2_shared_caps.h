/* SPDX-License-Identifier: MPL-2.0 */
#ifndef YTTRIUM_VENUS2_SHARED_CAPS_H
#define YTTRIUM_VENUS2_SHARED_CAPS_H

#include <stdbool.h>
#include <stdint.h>

/* Only immutable physical-device properties are shared between images.
 * The layout, memory requirements and import handle belong to each image. */
struct yttrium_shared_format {
   uint64_t modifier;
   uint32_t planes;
   uint32_t version;
   uint32_t format;
   uint32_t views[2];
   uint32_t usage;
   uint32_t flags;
   uint32_t handle_types;
};

struct yttrium_shared_caps {
   struct yttrium_shared_format format;
   uint32_t max_width;
   uint32_t max_height;
   uint32_t external_features;
};

static inline bool
yttrium_shared_caps_match(const struct yttrium_shared_caps *caps,
                          const struct yttrium_shared_format *format,
                          uint32_t width, uint32_t height)
{
   const struct yttrium_shared_format *cached = &caps->format;
   return width && height &&
      width <= caps->max_width && height <= caps->max_height &&
      cached->modifier == format->modifier && cached->planes == format->planes &&
      cached->version == format->version && cached->format == format->format &&
      cached->views[0] == format->views[0] && cached->views[1] == format->views[1] &&
      cached->usage == format->usage && cached->flags == format->flags &&
      cached->handle_types == format->handle_types;
}

#endif

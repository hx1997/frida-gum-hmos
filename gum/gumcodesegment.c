/*
 * Copyright (C) 2016-2022 Ole André Vadla Ravnås <oleavr@nowsecure.com>
 *
 * Licence: wxWindows Library Licence, Version 3.1
 */

#include "gumcodesegment.h"

/**
 * GumCodeSegment: (skip)
 */

#if defined (__OHOS__)

#include <errno.h>
#include <sys/mman.h>
#include <string.h>

struct _GumCodeSegment
{
  gpointer data;
  gsize size;
  gsize virtual_size;
};

gboolean
gum_code_segment_is_supported (void)
{
  return TRUE;
}

GumCodeSegment *
gum_code_segment_new (gsize size, const GumAddressSpec * spec)
{
  GumCodeSegment * segment;
  guint page_size = gum_query_page_size ();
  guint num_pages = (size + page_size - 1) / page_size;
  gpointer data;

  if (spec != NULL)
    data = gum_try_alloc_n_pages_near (num_pages, GUM_PAGE_RW, spec);
  else
    data = gum_alloc_n_pages (num_pages, GUM_PAGE_RW);
  if (data == NULL)
    return NULL;

  segment = g_new (GumCodeSegment, 1);
  segment->data = data;
  segment->size = size;
  segment->virtual_size = num_pages * page_size;

  return segment;
}

void
gum_code_segment_free (GumCodeSegment * segment)
{
  gum_free_pages (segment->data);
  g_free (segment);
}

gpointer
gum_code_segment_get_address (GumCodeSegment * self)
{
  return self->data;
}

gsize
gum_code_segment_get_size (GumCodeSegment * self)
{
  return self->size;
}

gsize
gum_code_segment_get_virtual_size (GumCodeSegment * self)
{
  return self->virtual_size;
}

void
gum_code_segment_realize (GumCodeSegment * self)
{
  gum_clear_cache (self->data, self->virtual_size);
  if (!gum_try_mprotect (self->data, self->virtual_size, GUM_PAGE_RX))
  {
    gint mprotect_errno = errno;

    g_error ("Unable to make OHOS code segment executable: %s (EINVAL here "
        "means the JITFORT window was not granted to this process)",
        g_strerror (mprotect_errno));
  }
}

void
gum_code_segment_map (GumCodeSegment * self, gsize source_offset,
                      gsize source_size, gpointer target_address)
{
  gpointer source = (guint8 *) self->data + source_offset;
  gpointer staging, mapped;

  /* The allocator commits its segment in place. */
  if (target_address == source)
    return;

  /* Keep the source intact: callers may map it more than once. Prepare RX
   * before replacing the live page, so it is never temporarily non-executable.
   */
  staging = mmap (NULL, source_size, PROT_READ | PROT_WRITE,
      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (staging == MAP_FAILED)
    g_error ("Unable to allocate OHOS code staging pages");
  memcpy (staging, source, source_size);
  gum_clear_cache (staging, source_size);
  if (!gum_try_mprotect (staging, source_size, GUM_PAGE_RX))
  {
    gint mprotect_errno = errno;

    munmap (staging, source_size);
    g_error ("Unable to make OHOS code staging pages executable: %s",
        g_strerror (mprotect_errno));
  }

  mapped = mremap (staging, source_size, source_size,
      MREMAP_MAYMOVE | MREMAP_FIXED, target_address);
  if (mapped == MAP_FAILED)
  {
    gint mremap_errno = errno;

    munmap (staging, source_size);
    g_error ("Unable to map OHOS code staging pages: %s",
        g_strerror (mremap_errno));
  }
}

gboolean
gum_code_segment_mark (gpointer code, gsize size, GError ** error)
{
  if (gum_try_mprotect (code, size, GUM_PAGE_RX))
    return TRUE;

  g_set_error (error, GUM_ERROR, GUM_ERROR_NOT_SUPPORTED,
      "Unable to mark code executable");
  return FALSE;
}

#elif !(defined (HAVE_DARWIN) && defined (HAVE_JAILBREAK))

gboolean
gum_code_segment_is_supported (void)
{
  return FALSE;
}

GumCodeSegment *
gum_code_segment_new (gsize size,
                      const GumAddressSpec * spec)
{
  return NULL;
}

void
gum_code_segment_free (GumCodeSegment * segment)
{
}

gpointer
gum_code_segment_get_address (GumCodeSegment * self)
{
  return NULL;
}

gsize
gum_code_segment_get_size (GumCodeSegment * self)
{
  return 0;
}

gsize
gum_code_segment_get_virtual_size (GumCodeSegment * self)
{
  return 0;
}

void
gum_code_segment_realize (GumCodeSegment * self)
{
}

void
gum_code_segment_map (GumCodeSegment * self,
                      gsize source_offset,
                      gsize source_size,
                      gpointer target_address)
{
}

gboolean
gum_code_segment_mark (gpointer code,
                       gsize size,
                       GError ** error)
{
  g_set_error (error, GUM_ERROR, GUM_ERROR_NOT_SUPPORTED, "Not supported");
  return FALSE;
}

#endif

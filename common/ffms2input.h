/*
 * Copyright (c) 2026, Alliance for Open Media. All rights reserved.
 *
 * This source code is subject to the terms of the BSD 2 Clause License and
 * the Alliance for Open Media Patent License 1.0. If the BSD 2 Clause License
 * was not distributed with this source code in the LICENSE file, you can
 * obtain it at www.aomedia.org/license/software. If the Alliance for Open
 * Media Patent License 1.0 was not distributed with this source code in the
 * PATENTS file, you can obtain it at www.aomedia.org/license/patent.
 */

#ifndef AOM_COMMON_FFMS2INPUT_H_
#define AOM_COMMON_FFMS2INPUT_H_

#include "aom/aom_image.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ffms2_input ffms2_input;

struct ffms2_input {
  void *video_source;
  void *index;
  int track_num;
  int num_frames;
  int current_frame;
  int pic_w;
  int pic_h;
  int fps_n;
  int fps_d;
  int par_n;
  int par_d;
  aom_img_fmt_t aom_fmt;
  unsigned int bit_depth;
  int chroma_subsampling_x;
  int chroma_subsampling_y;
  aom_color_primaries_t color_primaries;
  int has_color_primaries;
  aom_transfer_characteristics_t transfer_characteristics;
  int has_transfer_characteristics;
  aom_matrix_coefficients_t matrix_coefficients;
  int has_matrix_coefficients;
  aom_color_range_t color_range;
  int has_color_range;
  aom_chroma_sample_position_t chroma_sample_position;
  int has_chroma_sample_position;
};

/**
 * Open the input file using FFMS2. Populates |ffms2_ctx| with stream
 * properties and detected color metadata without forcing bit-depth conversion.
 *
 * Returns 0 on success, -1 on failure.
 */
int ffms2_input_open(ffms2_input *ffms2_ctx, const char *filename);

/**
 * Close an open FFMS2 input context and release its resources.
 */
void ffms2_input_close(ffms2_input *ffms2_ctx);

/**
 * Fetch the next video frame from |ffms2_ctx| into |img|.
 *
 * Returns 1 on success, 0 on EOF or error.
 */
int ffms2_input_fetch_frame(ffms2_input *ffms2_ctx, aom_image_t *img);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif  // AOM_COMMON_FFMS2INPUT_H_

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

#include "common/ffms2input.h"

#include "config/aom_config.h"

#include <ffms.h>
#include <stdio.h>
#include <string.h>

struct ffms2_pix_fmt_entry {
  const char *name;
  aom_img_fmt_t aom_fmt;
  unsigned int bit_depth;
  int csx;
  int csy;
};

static const struct ffms2_pix_fmt_entry kSupportedPixFmts[] = {
  { "yuv420p", AOM_IMG_FMT_I420, 8, 1, 1 },
  { "yuv422p", AOM_IMG_FMT_I422, 8, 1, 0 },
  { "yuv444p", AOM_IMG_FMT_I444, 8, 0, 0 },
#if CONFIG_AV1_HIGHBITDEPTH
  { "yuv420p10le", AOM_IMG_FMT_I42016, 10, 1, 1 },
  { "yuv422p10le", AOM_IMG_FMT_I42216, 10, 1, 0 },
  { "yuv444p10le", AOM_IMG_FMT_I44416, 10, 0, 0 },
  { "yuv420p12le", AOM_IMG_FMT_I42016, 12, 1, 1 },
  { "yuv422p12le", AOM_IMG_FMT_I42216, 12, 1, 0 },
  { "yuv444p12le", AOM_IMG_FMT_I44416, 12, 0, 0 },
#endif
};

#define NUM_SUPPORTED_PIX_FMTS \
  (sizeof(kSupportedPixFmts) / sizeof(kSupportedPixFmts[0]))

static int is_valid_color_primaries(int cp) {
  if (cp == AOM_CICP_CP_UNSPECIFIED) return 0;
  if (cp >= AOM_CICP_CP_BT_709 && cp <= AOM_CICP_CP_SMPTE_432 &&
      cp != AOM_CICP_CP_RESERVED_3) {
    return 1;
  }
  return cp == AOM_CICP_CP_EBU_3213;
}

static int is_valid_transfer_characteristics(int tc) {
  if (tc == AOM_CICP_TC_UNSPECIFIED) return 0;
  return tc >= AOM_CICP_TC_BT_709 && tc <= AOM_CICP_TC_HLG &&
         tc != AOM_CICP_TC_RESERVED_3;
}

static int is_valid_matrix_coefficients(int mc) {
  if (mc == AOM_CICP_MC_UNSPECIFIED) return 0;
  return mc >= AOM_CICP_MC_IDENTITY && mc <= AOM_CICP_MC_YCGCO_RO &&
         mc != AOM_CICP_MC_RESERVED_3;
}

static void extract_color_metadata(ffms2_input *ffms2_ctx,
                                   const FFMS_Frame *frame) {
  if (is_valid_color_primaries(frame->ColorPrimaries)) {
    ffms2_ctx->color_primaries = (aom_color_primaries_t)frame->ColorPrimaries;
    ffms2_ctx->has_color_primaries = 1;
  }
  if (is_valid_transfer_characteristics(frame->TransferCharateristics)) {
    ffms2_ctx->transfer_characteristics =
        (aom_transfer_characteristics_t)frame->TransferCharateristics;
    ffms2_ctx->has_transfer_characteristics = 1;
  }
  if (is_valid_matrix_coefficients(frame->ColorSpace)) {
    ffms2_ctx->matrix_coefficients =
        (aom_matrix_coefficients_t)frame->ColorSpace;
    ffms2_ctx->has_matrix_coefficients = 1;
  }

  if (frame->ColorRange == FFMS_CR_JPEG) {
    ffms2_ctx->color_range = AOM_CR_FULL_RANGE;
    ffms2_ctx->has_color_range = 1;
  } else if (frame->ColorRange == FFMS_CR_MPEG) {
    ffms2_ctx->color_range = AOM_CR_STUDIO_RANGE;
    ffms2_ctx->has_color_range = 1;
  } else {
    ffms2_ctx->color_range = AOM_CR_STUDIO_RANGE;
    ffms2_ctx->has_color_range = 0;
  }

  if (frame->ChromaLocation == FFMS_LOC_LEFT) {
    ffms2_ctx->chroma_sample_position = AOM_CSP_VERTICAL;
    ffms2_ctx->has_chroma_sample_position = 1;
  } else if (frame->ChromaLocation == FFMS_LOC_TOPLEFT) {
    ffms2_ctx->chroma_sample_position = AOM_CSP_COLOCATED;
    ffms2_ctx->has_chroma_sample_position = 1;
  } else {
    ffms2_ctx->chroma_sample_position = AOM_CSP_UNKNOWN;
    ffms2_ctx->has_chroma_sample_position = 0;
  }
}

static int gcd_int(int a, int b) {
  while (b != 0) {
    int t = a % b;
    a = b;
    b = t;
  }
  return a > 0 ? a : 1;
}

static void normalize_framerate(int *fps_n, int *fps_d) {
  static const int kNtscRates[][2] = {
    { 24000, 1001 },
    { 30000, 1001 },
    { 48000, 1001 },
    { 60000, 1001 },
    { 120000, 1001 },
  };
  const int g = gcd_int(*fps_n, *fps_d);
  *fps_n /= g;
  *fps_d /= g;
  const double fps = (double)(*fps_n) / (double)(*fps_d);
  for (size_t i = 0; i < sizeof(kNtscRates) / sizeof(kNtscRates[0]); ++i) {
    const double target =
        (double)kNtscRates[i][0] / (double)kNtscRates[i][1];
    double diff = fps - target;
    if (diff < 0.0) diff = -diff;
    if (diff <= target * 2e-5) {
      *fps_n = kNtscRates[i][0];
      *fps_d = kNtscRates[i][1];
      return;
    }
  }
}

int ffms2_input_open(ffms2_input *ffms2_ctx, const char *filename) {
  static int ffms_initialized = 0;
  FFMS_ErrorInfo err_info;
  char errmsg[1024];
  FFMS_Indexer *indexer = NULL;
  FFMS_Index *ffms_index = NULL;
  FFMS_VideoSource *video_source = NULL;
  const FFMS_VideoProperties *props = NULL;
  const FFMS_Frame *test_frame = NULL;
  const FFMS_Frame *conv_frame = NULL;
  int pixfmts[NUM_SUPPORTED_PIX_FMTS + 1];
  int pixfmt_ids[NUM_SUPPORTED_PIX_FMTS];
  int num_pixfmts = 0;
  int track_num = -1;
  int matched = 0;

  if (!ffms2_ctx || !filename) return -1;
  memset(ffms2_ctx, 0, sizeof(*ffms2_ctx));

  if (!ffms_initialized) {
    FFMS_Init(0, 0);
    ffms_initialized = 1;
  }

  err_info.Buffer = errmsg;
  err_info.BufferSize = sizeof(errmsg);
  err_info.ErrorType = FFMS_ERROR_SUCCESS;
  err_info.SubType = FFMS_ERROR_SUCCESS;

  indexer = FFMS_CreateIndexer(filename, &err_info);
  if (!indexer) {
    fprintf(stderr, "FFMS2 error: failed to create indexer for %s: %s\n",
            filename, errmsg);
    return -1;
  }

  ffms_index = FFMS_DoIndexing2(indexer, FFMS_IEH_ABORT, &err_info);
  if (!ffms_index) {
    fprintf(stderr, "FFMS2 error: failed to index %s: %s\n", filename,
            errmsg);
    return -1;
  }

  track_num = FFMS_GetFirstTrackOfType(ffms_index, FFMS_TYPE_VIDEO, &err_info);
  if (track_num < 0) {
    fprintf(stderr, "FFMS2 error: no video tracks found in %s\n", filename);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  video_source = FFMS_CreateVideoSource(filename, track_num, ffms_index, -1,
                                        FFMS_SEEK_NORMAL, &err_info);
  if (!video_source) {
    fprintf(stderr, "FFMS2 error: failed to create video source for %s: %s\n",
            filename, errmsg);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  props = FFMS_GetVideoProperties(video_source);
  if (!props || props->NumFrames <= 0) {
    fprintf(stderr, "FFMS2 error: invalid video properties for %s\n", filename);
    FFMS_DestroyVideoSource(video_source);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  test_frame = FFMS_GetFrame(video_source, 0, &err_info);
  if (!test_frame || test_frame->EncodedWidth <= 0 ||
      test_frame->EncodedHeight <= 0) {
    fprintf(stderr, "FFMS2 error: failed to read initial frame from %s: %s\n",
            filename, test_frame ? "invalid dimensions" : errmsg);
    FFMS_DestroyVideoSource(video_source);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  extract_color_metadata(ffms2_ctx, test_frame);

  for (size_t i = 0; i < NUM_SUPPORTED_PIX_FMTS; ++i) {
    pixfmt_ids[i] = FFMS_GetPixFmt(kSupportedPixFmts[i].name);
    if (pixfmt_ids[i] >= 0) {
      pixfmts[num_pixfmts++] = pixfmt_ids[i];
    }
  }
  pixfmts[num_pixfmts] = -1;

  if (num_pixfmts == 0 ||
      FFMS_SetOutputFormatV2(video_source, pixfmts, test_frame->EncodedWidth,
                             test_frame->EncodedHeight, FFMS_RESIZER_BILINEAR,
                             &err_info)) {
    fprintf(stderr, "FFMS2 error: failed to set output format for %s: %s\n",
            filename, errmsg);
    FFMS_DestroyVideoSource(video_source);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  conv_frame = FFMS_GetFrame(video_source, 0, &err_info);
  if (!conv_frame) {
    fprintf(stderr, "FFMS2 error: failed to decode frame 0 from %s: %s\n",
            filename, errmsg);
    FFMS_DestroyVideoSource(video_source);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  for (size_t i = 0; i < NUM_SUPPORTED_PIX_FMTS; ++i) {
    if (pixfmt_ids[i] >= 0 &&
        conv_frame->ConvertedPixelFormat == pixfmt_ids[i]) {
      ffms2_ctx->aom_fmt = kSupportedPixFmts[i].aom_fmt;
      ffms2_ctx->bit_depth = kSupportedPixFmts[i].bit_depth;
      ffms2_ctx->chroma_subsampling_x = kSupportedPixFmts[i].csx;
      ffms2_ctx->chroma_subsampling_y = kSupportedPixFmts[i].csy;
      matched = 1;
      break;
    }
  }

  if (!matched) {
    fprintf(stderr, "FFMS2 error: unsupported converted pixel format (%d)\n",
            conv_frame->ConvertedPixelFormat);
    FFMS_DestroyVideoSource(video_source);
    FFMS_DestroyIndex(ffms_index);
    return -1;
  }

  if (ffms2_ctx->chroma_subsampling_x != 1 ||
      ffms2_ctx->chroma_subsampling_y != 1) {
    ffms2_ctx->has_chroma_sample_position = 0;
  }
  if (ffms2_ctx->has_matrix_coefficients &&
      ffms2_ctx->matrix_coefficients == AOM_CICP_MC_IDENTITY &&
      (ffms2_ctx->chroma_subsampling_x != 0 ||
       ffms2_ctx->chroma_subsampling_y != 0)) {
    ffms2_ctx->has_matrix_coefficients = 0;
  }

  ffms2_ctx->video_source = video_source;
  ffms2_ctx->index = ffms_index;
  ffms2_ctx->track_num = track_num;
  ffms2_ctx->num_frames = props->NumFrames;
  ffms2_ctx->current_frame = 0;
  ffms2_ctx->pic_w = test_frame->EncodedWidth;
  ffms2_ctx->pic_h = test_frame->EncodedHeight;

  if (props->FPSNumerator > 0 && props->FPSDenominator > 0) {
    ffms2_ctx->fps_n = props->FPSNumerator;
    ffms2_ctx->fps_d = props->FPSDenominator;
    normalize_framerate(&ffms2_ctx->fps_n, &ffms2_ctx->fps_d);
  } else {
    ffms2_ctx->fps_n = 30;
    ffms2_ctx->fps_d = 1;
  }

  if (props->SARNum > 0 && props->SARDen > 0) {
    ffms2_ctx->par_n = props->SARNum;
    ffms2_ctx->par_d = props->SARDen;
  } else {
    ffms2_ctx->par_n = 1;
    ffms2_ctx->par_d = 1;
  }

  return 0;
}

void ffms2_input_close(ffms2_input *ffms2_ctx) {
  if (!ffms2_ctx) return;
  if (ffms2_ctx->video_source) {
    FFMS_DestroyVideoSource((FFMS_VideoSource *)ffms2_ctx->video_source);
  }
  if (ffms2_ctx->index) {
    FFMS_DestroyIndex((FFMS_Index *)ffms2_ctx->index);
  }
  memset(ffms2_ctx, 0, sizeof(*ffms2_ctx));
}

int ffms2_input_fetch_frame(ffms2_input *ffms2_ctx, aom_image_t *img) {
  FFMS_ErrorInfo err_info;
  char errmsg[1024];
  const FFMS_Frame *frame = NULL;
  size_t bytes_per_sample;

  if (!ffms2_ctx || !ffms2_ctx->video_source || !img) return 0;
  if (ffms2_ctx->current_frame >= ffms2_ctx->num_frames) return 0;

  err_info.Buffer = errmsg;
  err_info.BufferSize = sizeof(errmsg);
  err_info.ErrorType = FFMS_ERROR_SUCCESS;
  err_info.SubType = FFMS_ERROR_SUCCESS;

  frame = FFMS_GetFrame((FFMS_VideoSource *)ffms2_ctx->video_source,
                        ffms2_ctx->current_frame, &err_info);
  if (!frame) {
    fprintf(stderr, "FFMS2 error: failed to get frame %d: %s\n",
            ffms2_ctx->current_frame, errmsg);
    return 0;
  }
  ffms2_ctx->current_frame++;

  bytes_per_sample = (img->fmt & AOM_IMG_FMT_HIGHBITDEPTH) ? 2 : 1;
  for (int plane = 0; plane < 3; ++plane) {
    const int plane_w = aom_img_plane_width(img, plane);
    const int plane_h = aom_img_plane_height(img, plane);
    const size_t row_bytes = (size_t)plane_w * bytes_per_sample;
    const uint8_t *src = frame->Data[plane];
    uint8_t *dst = img->planes[plane];

    if (!src || !dst) return 0;
    for (int y = 0; y < plane_h; ++y) {
      memcpy(dst, src, row_bytes);
      src += frame->Linesize[plane];
      dst += img->stride[plane];
    }
  }

  return 1;
}

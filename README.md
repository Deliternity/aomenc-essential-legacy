# aomenc-essential

A sensible-defaults and quality-of-life fork of upstream `libaom` / `aomenc`.

## Changes

- **Updated out-of-the-box defaults**: `--cpu-used=4`, `--end-usage=q`, `--cq-level=21`, `--bit-depth=10`, `--passes=1`, `--threads=2`, `--arnr-strength=2`, `--enable-dnl-denoising=0`, `--kf-min-dist=33` and `--kf-max-dist=225`.
- **Keyframe blocking fix**: Disables temporal filtering on keyframes when `--enable-keyframe-filtering=1` and `--arnr-strength > 0`.
- **Optional FFMS2 direct video input**: Build with `-DCONFIG_FFMS2=1` (and `-DSTATIC_LINK_FFMS2=1` for static linking) to decode containers directly without piping, with automatic color metadata signaling.
- **SVT-AV1-Essential-style progress bar**: `--progress=2` by default, with automatic fallback when running under tools such as Av1an.
- **Detailed `--version` output**: Shows version, compiler, commit info, and enabled features (also displayed when invoked with no arguments).
- **Streamlined `--help`**: Displays commonly used options; use `--full-help` for the complete option list.

## Building from Source

Based on the [codecs.wiki `aomenc` build guide](https://codecs.wiki/docs/encoders/aomenc):

```sh
git clone https://github.com/nekotrix/aomenc-essential.git
cd aomenc-essential && mkdir aom_build && cd aom_build
cmake .. -DBUILD_SHARED_LIBS=0 -DENABLE_DOCS=0 -DCONFIG_TUNE_BUTTERAUGLI=0 -DCONFIG_TUNE_VMAF=0 -DCONFIG_AV1_DECODER=0 -DENABLE_TESTS=0 -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS="-flto -O3 -march=native" -DCMAKE_C_FLAGS="-flto -O3 -march=native -pipe -fno-plt" -DCMAKE_LD_FLAGS="-flto -O3 -march=native"
make -j$(nproc)
```

Optionally install system-wide:

```sh
make install
```

To enable FFMS2 input support, append `-DCONFIG_FFMS2=1` to the `cmake` command above.

## Contributing

All ideas, suggestions, and contributions are welcome in this repository; community involvement is welcomed with open arms!

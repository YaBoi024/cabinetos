// The decoders and the encoders behind imagecodec.h: libpng, libjpeg, and
// SDL3_image for every other format, one at a time behind decodeOther's mutex.
// Moved out of image.cpp in the restructure (#398).

#include "imagecodec.h"

#include <SDL3_image/SDL_image.h>
#include <jpeglib.h>
#include <png.h>

#include <algorithm>
#include <csetjmp>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace ui {
namespace {

bool decodePNG(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, int& w, int& h) {
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, in.data(), in.size())) return false;
    img.format = PNG_FORMAT_RGBA;
    out.resize(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, out.data(), 0, nullptr)) {
        png_image_free(&img);
        return false;
    }
    w = static_cast<int>(img.width);
    h = static_cast<int>(img.height);
    return true;
}

struct JpegError {
    jpeg_error_mgr mgr;
    jmp_buf escape;
};

void jpegFail(j_common_ptr cinfo) {
    // libjpeg's default error handler calls exit(). A malformed cover from a
    // server must not be able to take the console down with it.
    longjmp(reinterpret_cast<JpegError*>(cinfo->err)->escape, 1);
}

bool decodeJPEG(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, int& w, int& h) {
    jpeg_decompress_struct cinfo{};
    JpegError err{};
    cinfo.err = jpeg_std_error(&err.mgr);
    err.mgr.error_exit = jpegFail;
    if (setjmp(err.escape)) {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, in.data(), static_cast<unsigned long>(in.size()));
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    // Ask libjpeg for RGBA directly where it can; otherwise take RGB and widen.
    cinfo.out_color_space = JCS_EXT_RGBA;
    if (!jpeg_start_decompress(&cinfo)) {
        jpeg_destroy_decompress(&cinfo);
        return false;
    }
    w = static_cast<int>(cinfo.output_width);
    h = static_cast<int>(cinfo.output_height);
    const int comps = cinfo.output_components;
    out.resize(static_cast<size_t>(w) * h * 4);

    std::vector<uint8_t> row(static_cast<size_t>(w) * comps);
    while (cinfo.output_scanline < cinfo.output_height) {
        uint8_t* ptr = row.data();
        const int y = static_cast<int>(cinfo.output_scanline);
        jpeg_read_scanlines(&cinfo, &ptr, 1);
        uint8_t* dst = out.data() + static_cast<size_t>(y) * w * 4;
        if (comps == 4) {
            std::memcpy(dst, row.data(), static_cast<size_t>(w) * 4);
        } else if (comps == 3) {
            for (int x = 0; x < w; ++x) {
                dst[x * 4 + 0] = row[x * 3 + 0];
                dst[x * 4 + 1] = row[x * 3 + 1];
                dst[x * 4 + 2] = row[x * 3 + 2];
                dst[x * 4 + 3] = 255;
            }
        } else if (comps == 1) {
            for (int x = 0; x < w; ++x) {
                dst[x * 4 + 0] = dst[x * 4 + 1] = dst[x * 4 + 2] = row[x];
                dst[x * 4 + 3] = 255;
            }
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return true;
}

}  // namespace

bool encodePNG(const std::vector<uint8_t>& rgba, unsigned width, unsigned height,
               std::vector<uint8_t>& out) {
    if (width == 0 || height == 0 || rgba.size() < static_cast<size_t>(width) * height * 4)
        return false;
    // RGB, not RGBA: a quarter smaller, and there is no transparency to keep.
    std::vector<uint8_t> rgb(static_cast<size_t>(width) * height * 3);
    for (size_t i = 0, j = 0; j < rgb.size(); i += 4, j += 3) {
        rgb[j] = rgba[i];
        rgb[j + 1] = rgba[i + 1];
        rgb[j + 2] = rgba[i + 2];
    }
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    img.width = width;
    img.height = height;
    img.format = PNG_FORMAT_RGB;
    // COMPRESSED ONCE, into room for the largest it can be. Asked its size
    // first with no buffer, libpng compresses the whole picture to answer, so
    // every picture was made twice (#726: the same bytes in half the time).
    png_alloc_size_t size = PNG_IMAGE_PNG_SIZE_MAX(img);
    out.resize(size);
    if (!png_image_write_to_memory(&img, out.data(), &size, 0, rgb.data(), 0, nullptr)) {
        out.clear();
        return false;
    }
    out.resize(size);
    out.shrink_to_fit();
    return true;
}

bool encodeJPEG(const std::vector<uint8_t>& rgba, unsigned width, unsigned height, int quality,
                std::vector<uint8_t>& out) {
    if (width == 0 || height == 0 || rgba.size() < static_cast<size_t>(width) * height * 4)
        return false;
    jpeg_compress_struct cinfo{};
    JpegError err{};
    cinfo.err = jpeg_std_error(&err.mgr);
    err.mgr.error_exit = jpegFail;
    unsigned char* mem = nullptr;
    unsigned long memSize = 0;
    if (setjmp(err.escape)) {
        jpeg_destroy_compress(&cinfo);
        std::free(mem);
        return false;
    }
    jpeg_create_compress(&cinfo);
    jpeg_mem_dest(&cinfo, &mem, &memSize);
    cinfo.image_width = width;
    cinfo.image_height = height;
    // The alpha is read past, not kept: a cover is opaque.
    cinfo.input_components = 4;
    cinfo.in_color_space = JCS_EXT_RGBA;
    jpeg_set_defaults(&cinfo);
    jpeg_set_quality(&cinfo, quality, TRUE);
    jpeg_start_compress(&cinfo, TRUE);
    while (cinfo.next_scanline < cinfo.image_height) {
        auto* row = const_cast<uint8_t*>(rgba.data() +
                                         static_cast<size_t>(cinfo.next_scanline) * width * 4);
        jpeg_write_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_compress(&cinfo);
    jpeg_destroy_compress(&cinfo);
    out.assign(mem, mem + memSize);
    std::free(mem);
    return true;
}

void resizeRGBA(std::vector<uint8_t>& rgba, unsigned& width, unsigned& height, unsigned toWidth,
                unsigned toHeight) {
    if ((toWidth == width && toHeight == height) || toWidth == 0 || toHeight == 0 || width == 0 ||
        height == 0 || rgba.size() < static_cast<size_t>(width) * height * 4)
        return;
    // WHOLE NUMBERS ALL THE WAY. Counted in a toWidth'th of an old pixel, old
    // pixel i covers [i * toWidth, (i + 1) * toWidth) and new pixel x covers
    // [x * width, (x + 1) * width), so what they share is exact, and a plain
    // colour stays itself. The same down the rows; a new pixel's parts add up
    // to width * height.
    std::vector<uint8_t> out(static_cast<size_t>(toWidth) * toHeight * 4);
    std::vector<uint32_t> rows(static_cast<size_t>(width) * 4);
    const double part = 1.0 / (static_cast<double>(width) * height);
    uint8_t* dst = out.data();
    for (unsigned y = 0; y < toHeight; ++y) {
        const uint64_t y0 = static_cast<uint64_t>(y) * height, y1 = y0 + height;
        std::fill(rows.begin(), rows.end(), 0u);
        for (uint64_t sy = y0 / toHeight; sy * toHeight < y1; ++sy) {
            const uint32_t shared = static_cast<uint32_t>(std::min(y1, (sy + 1) * toHeight) -
                                                          std::max(y0, sy * toHeight));
            const uint8_t* src = rgba.data() + sy * width * 4;
            for (size_t i = 0; i < rows.size(); ++i) rows[i] += shared * src[i];
        }
        for (unsigned x = 0; x < toWidth; ++x, dst += 4) {
            const uint64_t x0 = static_cast<uint64_t>(x) * width, x1 = x0 + width;
            int64_t sum[4] = {0, 0, 0, 0};
            for (uint64_t sx = x0 / toWidth; sx * toWidth < x1; ++sx) {
                const int64_t shared = static_cast<int64_t>(std::min(x1, (sx + 1) * toWidth) -
                                                            std::max(x0, sx * toWidth));
                for (size_t c = 0; c < 4; ++c) sum[c] += shared * rows[sx * 4 + c];
            }
            for (size_t c = 0; c < 4; ++c)
                dst[c] = static_cast<uint8_t>(static_cast<double>(sum[c]) * part + 0.5);
        }
    }
    rgba = std::move(out);
    width = toWidth;
    height = toHeight;
}

void shrinkRGBA(std::vector<uint8_t>& rgba, unsigned& width, unsigned& height,
                unsigned maxWidth) {
    if (maxWidth == 0 || width <= maxWidth || height == 0) return;
    resizeRGBA(rgba, width, height, maxWidth,
               std::max(1u, static_cast<unsigned>(
                                (static_cast<uint64_t>(height) * maxWidth + width / 2) / width)));
}

// EVERY FORMAT RomM TAKES FOR A COVER (MMagTech, 2026-10-13: "any image format
// a cover can be according to RomM's standards"). RomM 5.4 accepts PNG, JPEG,
// WebP, GIF, AVIF, BMP and TIFF (`ALLOWED_IMAGE_EXTENSIONS`), keeps an
// uploaded cover in the format it came in, stores a large cover as the bytes
// the metadata site sent, and writes an animated cover's small copy as WebP
// even when it is named .png. Until now anything but PNG and JPEG decoded to
// nothing and the tile stayed blank, silently (#341).
//
// PNG and JPEG keep their own decoders above. SDL3_image reads the rest: GIF
// and BMP itself, WebP, AVIF and TIFF through libwebp, libavif and libtiff,
// which it loads the first time one is needed. An animated picture shows its
// first frame. One at a time: these are rare, and SDL3_image's first load of a
// decoder library is not made for four workers arriving at once.
static bool decodeOther(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, int& w, int& h) {
    static std::mutex m;
    std::lock_guard<std::mutex> lock(m);
    SDL_IOStream* io = SDL_IOFromConstMem(in.data(), in.size());
    if (!io) return false;
    SDL_Surface* src = IMG_Load_IO(io, true);
    if (!src) return false;
    SDL_Surface* rgba = SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(src);
    if (!rgba) return false;
    bool ok = rgba->w > 0 && rgba->h > 0 && SDL_LockSurface(rgba);
    if (ok) {
        w = rgba->w;
        h = rgba->h;
        const size_t row = static_cast<size_t>(w) * 4;
        out.resize(row * h);
        const auto* px = static_cast<const uint8_t*>(rgba->pixels);
        for (int y = 0; y < h; ++y)
            std::memcpy(out.data() + row * y, px + static_cast<size_t>(rgba->pitch) * y, row);
        SDL_UnlockSurface(rgba);
    }
    SDL_DestroySurface(rgba);
    return ok;
}

bool decodeImage(const std::vector<uint8_t>& enc, std::vector<uint8_t>& rgba, int& w,
                 int& h) {
    if (enc.size() < 12) return false;
    static const uint8_t kPNG[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (std::memcmp(enc.data(), kPNG, 8) == 0) return decodePNG(enc, rgba, w, h);
    if (enc[0] == 0xFF && enc[1] == 0xD8) return decodeJPEG(enc, rgba, w, h);
    return decodeOther(enc, rgba, w, h);
}

}  // namespace ui

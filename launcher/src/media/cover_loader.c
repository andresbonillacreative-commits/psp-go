#include "cover_loader.h"
#include <pspiofilemgr.h>
#include <pspkernel.h>
#include <png.h>
#include <zlib.h>
#include <ctype.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ASSET_BYTES (1024 * 512) /* 512 KiB max por PNG/SFO para proteger RAM */

static int ends_with_ci(const char *str, const char *suffix) {
    size_t slen = strlen(str);
    size_t suflen = strlen(suffix);
    if (slen < suflen) return 0;
    const char *p = str + (slen - suflen);
    for (size_t i = 0; i < suflen; i++) {
        if (tolower((unsigned char)p[i]) != tolower((unsigned char)suffix[i])) return 0;
    }
    return 1;
}

static int next_pow2(int v) {
    int p = 1;
    while (p < v && p < 512) p <<= 1;
    return p;
}

static uint32_t rd_u32(const unsigned char *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_u16(const unsigned char *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

/* ---------- Lector abstracto de sectores (soporta ISO plano y CSO zlib) ---------- */

typedef struct {
    SceUID    fd;
    int       is_cso;
    uint32_t  block_size;
    uint32_t  total_blocks;
    uint32_t  index_shift;
    uint32_t *index_table;
} DiscReader;

static int disc_open(DiscReader *dr, const char *path) {
    memset(dr, 0, sizeof(*dr));
    dr->fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (dr->fd < 0) return -1;

    unsigned char hdr[24];
    if (sceIoRead(dr->fd, hdr, 24) == 24 && memcmp(hdr, "CISO", 4) == 0) {
        uint64_t uncomp = (uint64_t)rd_u32(hdr + 8) | ((uint64_t)rd_u32(hdr + 12) << 32);
        dr->block_size = rd_u32(hdr + 16);
        dr->index_shift = hdr[21];
        if (dr->block_size != 2048 || uncomp == 0) {
            sceIoClose(dr->fd);
            return -1;
        }
        dr->total_blocks = (uint32_t)(uncomp / 2048);
        /* Solo indexamos hasta los primeros 65536 sectores (128 MB), donde viven PVD/PARAM.SFO/ICON0/PIC1 */
        uint32_t index_cap = (dr->total_blocks > 65536) ? 65536 : dr->total_blocks;
        dr->total_blocks = index_cap;
        size_t table_bytes = (size_t)(index_cap + 1) * sizeof(uint32_t);
        dr->index_table = (uint32_t *)malloc(table_bytes);
        if (!dr->index_table) {
            sceIoClose(dr->fd);
            return -1;
        }
        if (sceIoRead(dr->fd, dr->index_table, (int)table_bytes) != (int)table_bytes) {
            free(dr->index_table);
            sceIoClose(dr->fd);
            return -1;
        }
        dr->is_cso = 1;
    } else {
        dr->is_cso = 0;
        dr->block_size = 2048;
    }
    return 0;
}

static void disc_close(DiscReader *dr) {
    if (dr->index_table) free(dr->index_table);
    if (dr->fd >= 0) sceIoClose(dr->fd);
    memset(dr, 0, sizeof(*dr));
    dr->fd = -1;
}

static int disc_read_sector(DiscReader *dr, uint32_t lba, unsigned char *out2048) {
    if (!dr->is_cso) {
        if (sceIoLseek(dr->fd, (SceOff)lba * 2048, PSP_SEEK_SET) < 0) return -1;
        return (sceIoRead(dr->fd, out2048, 2048) == 2048) ? 0 : -1;
    }
    if (lba >= dr->total_blocks) return -1;

    uint32_t idx = dr->index_table[lba];
    uint32_t next = dr->index_table[lba + 1];
    int plain = (idx & 0x80000000U) != 0;
    uint64_t off = (uint64_t)(idx & 0x7FFFFFFFU) << dr->index_shift;
    uint64_t next_off = (uint64_t)(next & 0x7FFFFFFFU) << dr->index_shift;
    uint32_t comp_size = (next_off > off) ? (uint32_t)(next_off - off) : 2048;
    if (comp_size > 4096) comp_size = 4096;

    if (sceIoLseek(dr->fd, (SceOff)off, PSP_SEEK_SET) < 0) return -1;
    if (plain) {
        return (sceIoRead(dr->fd, out2048, 2048) == 2048) ? 0 : -1;
    }

    unsigned char zbuf[4096];
    int rd = sceIoRead(dr->fd, zbuf, (int)comp_size);
    if (rd <= 0) return -1;

    z_stream strm;
    memset(&strm, 0, sizeof(strm));
    strm.next_in = zbuf;
    strm.avail_in = (uInt)rd;
    strm.next_out = out2048;
    strm.avail_out = 2048;

    if (inflateInit2(&strm, -15) != Z_OK) return -1;
    int ret = inflate(&strm, Z_FINISH);
    inflateEnd(&strm);
    return (ret == Z_STREAM_END || strm.total_out == 2048) ? 0 : -1;
}

static int disc_read_range(DiscReader *dr, uint32_t start_lba, uint32_t byte_len, unsigned char **out_buf) {
    if (byte_len == 0 || byte_len > MAX_ASSET_BYTES) return -1;
    unsigned char *buf = (unsigned char *)malloc(byte_len);
    if (!buf) return -1;

    uint32_t remaining = byte_len;
    uint32_t lba = start_lba;
    uint32_t dst_off = 0;
    unsigned char sec[2048];

    while (remaining > 0) {
        if (disc_read_sector(dr, lba++, sec) < 0) {
            free(buf);
            return -1;
        }
        uint32_t chunk = (remaining < 2048) ? remaining : 2048;
        memcpy(buf + dst_off, sec, chunk);
        dst_off += chunk;
        remaining -= chunk;
    }
    *out_buf = buf;
    return 0;
}

static int ci_strncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        int ca = tolower((unsigned char)a[i]);
        int cb = tolower((unsigned char)b[i]);
        if (ca != cb) return ca - cb;
    }
    return 0;
}

static int iso_find_in_dir(DiscReader *dr, uint32_t dir_lba, uint32_t dir_len,
                           const char *target, uint32_t *out_lba, uint32_t *out_len) {
    uint32_t read_len = (dir_len > 16384) ? 16384 : dir_len;
    unsigned char *buf = NULL;
    if (disc_read_range(dr, dir_lba, read_len, &buf) < 0) return -1;

    uint32_t pos = 0;
    size_t tlen = strlen(target);
    int found = 0;

    while (pos < read_len) {
        uint8_t rec_len = buf[pos];
        if (rec_len == 0) {
            pos = ((pos / 2048) + 1) * 2048;
            continue;
        }
        uint8_t name_len = buf[pos + 32];
        if (name_len >= tlen && pos + 33 + name_len <= read_len) {
            if (ci_strncmp((const char *)(buf + pos + 33), target, tlen) == 0 &&
                (name_len == tlen || buf[pos + 33 + tlen] == ';')) {
                *out_lba = rd_u32(buf + pos + 2);
                *out_len = rd_u32(buf + pos + 10);
                found = 1;
                break;
            }
        }
        pos += rec_len;
    }

    free(buf);
    return found ? 0 : -1;
}

static int extract_from_disc(const char *disc_path, const char *psp_game_file,
                             unsigned char **out_buf, uint32_t *out_len) {
    DiscReader dr;
    if (disc_open(&dr, disc_path) < 0) return -1;

    unsigned char pvd[2048];
    if (disc_read_sector(&dr, 16, pvd) < 0 || memcmp(pvd + 1, "CD001", 5) != 0) {
        disc_close(&dr);
        return -1;
    }

    uint32_t root_lba = rd_u32(pvd + 158);
    uint32_t root_len = rd_u32(pvd + 166);
    uint32_t pg_lba = 0, pg_len = 0;
    if (iso_find_in_dir(&dr, root_lba, root_len, "PSP_GAME", &pg_lba, &pg_len) < 0) {
        disc_close(&dr);
        return -1;
    }

    uint32_t f_lba = 0, f_len = 0;
    if (iso_find_in_dir(&dr, pg_lba, pg_len, psp_game_file, &f_lba, &f_len) < 0) {
        disc_close(&dr);
        return -1;
    }

    int rc = disc_read_range(&dr, f_lba, f_len, out_buf);
    if (rc == 0) *out_len = f_len;
    disc_close(&dr);
    return rc;
}

/* ---------- Extractor PBP (EBOOT.PBP: PARAM.SFO=0, ICON0.PNG=1, PIC1.PNG=4) ---------- */

static int extract_from_pbp(const char *pbp_path, int section_idx,
                            unsigned char **out_buf, uint32_t *out_len) {
    SceUID fd = sceIoOpen(pbp_path, PSP_O_RDONLY, 0);
    if (fd < 0) return -1;

    unsigned char hdr[40];
    if (sceIoRead(fd, hdr, 40) != 40 || memcmp(hdr, "\0PBP", 4) != 0) {
        sceIoClose(fd);
        return -1;
    }

    uint32_t off = rd_u32(hdr + 8 + section_idx * 4);
    uint32_t next_off = rd_u32(hdr + 8 + (section_idx + 1) * 4);
    if (next_off <= off || (next_off - off) > MAX_ASSET_BYTES) {
        sceIoClose(fd);
        return -1;
    }

    uint32_t sz = next_off - off;
    unsigned char *buf = (unsigned char *)malloc(sz);
    if (!buf) {
        sceIoClose(fd);
        return -1;
    }

    if (sceIoLseek(fd, (SceOff)off, PSP_SEEK_SET) < 0 || sceIoRead(fd, buf, (int)sz) != (int)sz) {
        free(buf);
        sceIoClose(fd);
        return -1;
    }
    sceIoClose(fd);
    *out_buf = buf;
    *out_len = sz;
    return 0;
}

/* ---------- Parser PARAM.SFO ---------- */

static int parse_sfo_title(const unsigned char *buf, uint32_t len, char *out_title, int max_len) {
    if (len < 20 || memcmp(buf, "\0PSF", 4) != 0) return -1;
    uint32_t key_tbl = rd_u32(buf + 8);
    uint32_t data_tbl = rd_u32(buf + 12);
    uint32_t count = rd_u32(buf + 16);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t off = 20 + i * 16;
        if (off + 16 > len) break;
        uint16_t k_off = rd_u16(buf + off);
        uint16_t fmt = rd_u16(buf + off + 2);
        uint32_t d_len = rd_u32(buf + off + 4);
        uint32_t d_off = rd_u32(buf + off + 12);
        if (key_tbl + k_off >= len || data_tbl + d_off >= len) continue;
        if (strcmp((const char *)(buf + key_tbl + k_off), "TITLE") == 0 && fmt == 0x0204) {
            uint32_t copy_len = d_len;
            if (copy_len >= (uint32_t)max_len) copy_len = (uint32_t)(max_len - 1);
            memcpy(out_title, buf + data_tbl + d_off, copy_len);
            out_title[copy_len] = '\0';
            /* Reemplazar saltos de linea por espacios */
            for (int c = 0; out_title[c]; c++) {
                if (out_title[c] == '\n' || out_title[c] == '\r') out_title[c] = ' ';
            }
            return 0;
        }
    }
    return -1;
}

int cover_read_sfo_title(const char *file_path, char *out_title, int max_len) {
    unsigned char *buf = NULL;
    uint32_t len = 0;
    int rc = -1;

    if (ends_with_ci(file_path, ".iso") || ends_with_ci(file_path, ".cso")) {
        rc = extract_from_disc(file_path, "PARAM.SFO", &buf, &len);
    } else if (ends_with_ci(file_path, ".pbp")) {
        rc = extract_from_pbp(file_path, 0, &buf, &len);
    }
    if (rc < 0 || !buf) return -1;

    rc = parse_sfo_title(buf, len, out_title, max_len);
    free(buf);
    return rc;
}

/* ---------- Decodificador libpng en memoria -> textura GU RGBA8888 ---------- */

typedef struct {
    const unsigned char *data;
    size_t size;
    size_t pos;
} PngMemReader;

static void png_read_mem(png_structp png_ptr, png_bytep out, png_size_t count) {
    PngMemReader *r = (PngMemReader *)png_get_io_ptr(png_ptr);
    if (r->pos + count > r->size) {
        png_error(png_ptr, "EOF");
        return;
    }
    memcpy(out, r->data + r->pos, count);
    r->pos += count;
}

static int decode_png_to_gu(const unsigned char *png_data, uint32_t png_len, GuTexture *out_tex) {
    if (png_len < 8 || png_sig_cmp(png_data, 0, 8) != 0) return -1;

    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) return -1;
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) {
        png_destroy_read_struct(&png_ptr, NULL, NULL);
        return -1;
    }
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return -1;
    }

    PngMemReader reader = { png_data, png_len, 0 };
    png_set_read_fn(png_ptr, &reader, png_read_mem);
    png_read_info(png_ptr, info_ptr);

    png_uint_32 w = png_get_image_width(png_ptr, info_ptr);
    png_uint_32 h = png_get_image_height(png_ptr, info_ptr);
    int bit_depth = png_get_bit_depth(png_ptr, info_ptr);
    int color_type = png_get_color_type(png_ptr, info_ptr);

    if (w == 0 || h == 0 || w > 512 || h > 512) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return -1;
    }

    if (bit_depth == 16) png_set_strip_16(png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8) png_set_expand_gray_1_2_4_to_8(png_ptr);
    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) png_set_tRNS_to_alpha(png_ptr);
    if (color_type == PNG_COLOR_TYPE_RGB || color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_PALETTE) {
        png_set_filler(png_ptr, 0xFF, PNG_FILLER_AFTER);
    }
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA) {
        png_set_gray_to_rgb(png_ptr);
    }

    png_read_update_info(png_ptr, info_ptr);

    int tw = next_pow2((int)w);
    int th = next_pow2((int)h);
    uint32_t *pixels = (uint32_t *)memalign(16, (size_t)tw * (size_t)th * sizeof(uint32_t));
    if (!pixels) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return -1;
    }
    memset(pixels, 0, (size_t)tw * (size_t)th * sizeof(uint32_t));

    png_bytep *rows = (png_bytep *)malloc(sizeof(png_bytep) * h);
    if (!rows) {
        free(pixels);
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        return -1;
    }
    for (png_uint_32 y = 0; y < h; y++) {
        rows[y] = (png_bytep)(pixels + y * tw);
    }

    png_read_image(png_ptr, rows);
    free(rows);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);

    sceKernelDcacheWritebackInvalidateRange(pixels, (unsigned int)(tw * th * 4));

    out_tex->pixels = pixels;
    out_tex->width = (int)w;
    out_tex->height = (int)h;
    out_tex->tex_w = tw;
    out_tex->tex_h = th;
    return 0;
}

int cover_load_texture(const char *file_path, int want_pic1, GuTexture *out_tex) {
    if (!file_path || !out_tex) return -1;
    memset(out_tex, 0, sizeof(*out_tex));

    unsigned char *buf = NULL;
    uint32_t len = 0;
    int rc = -1;

    if (ends_with_ci(file_path, ".iso") || ends_with_ci(file_path, ".cso")) {
        rc = extract_from_disc(file_path, want_pic1 ? "PIC1.PNG" : "ICON0.PNG", &buf, &len);
    } else if (ends_with_ci(file_path, ".pbp")) {
        rc = extract_from_pbp(file_path, want_pic1 ? 4 : 1, &buf, &len);
    }
    if (rc < 0 || !buf) return -1;

    rc = decode_png_to_gu(buf, len, out_tex);
    free(buf);
    return rc;
}

void cover_free_texture(GuTexture *tex) {
    if (tex && tex->pixels) {
        free(tex->pixels);
        memset(tex, 0, sizeof(*tex));
    }
}

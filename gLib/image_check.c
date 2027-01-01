/**
@brief   画像ファイル（PNG，TGA）のデータの検証と画素の基礎処理
@file
@author  Fumi.Iseki (C)
@date    2026/12/30
*/

#include "image_check.h"

#include <string.h>
#include <stdlib.h>
#include <setjmp.h>
#include <limits.h>

#ifndef HAVE_ZLIB_H
  #ifndef DISABLE_ZLIB
    #define DISABLE_ZLIB
  #endif
#endif
#ifndef DISABLE_ZLIB
  #include <zlib.h>
#endif

#ifdef  DISABLE_PNG
  #undef  ENABLE_PNG
#endif
#ifdef  ENABLE_PNG
  #include <png.h>
#endif


/**
void  png_init_check_limit(PNGCheckLimit* lim)

PNG の検証の制限値を既定値（PNG_CHECK_DEFAULT_*）にする．

@param[out] lim  設定する制限値．NULL なら何もしない
*/
void  png_init_check_limit(PNGCheckLimit* lim)
{
    if (lim==NULL) return;
    lim->max_dim   = PNG_CHECK_DEFAULT_MAX_DIM;
    lim->max_raw   = PNG_CHECK_DEFAULT_MAX_RAW;
    lim->max_alloc = PNG_CHECK_DEFAULT_MAX_ALLOC;
    lim->max_chunk = PNG_CHECK_DEFAULT_MAX_CHUNK;
}


#ifndef DISABLE_ZLIB

static const PNGCheckLimit*  _png_limit(const PNGCheckLimit* lim, PNGCheckLimit* def)
{
    if (lim!=NULL) return lim;
    png_init_check_limit(def);
    return def;
}


static uint32_t  _be32u(const unsigned char* p)
{
    return ((uint32_t)p[0]<<24) | ((uint32_t)p[1]<<16) | ((uint32_t)p[2]<<8) | (uint32_t)p[3];
}

#endif  // DISABLE_ZLIB



///////////////////////////////////////////////////////////////////////////////////////////////
// PNG の構造の検証（独自の検査）
//

/**
int  check_png_structure(const unsigned char* data, size_t size, const PNGCheckLimit* lim)

PNG の構造を検査する（独自の検査．libpng は使わない）．
<ul>
<li>署名，全てのチャンクの長さ・範囲・種類・CRC，最初のチャンクが IHDR（13バイト），最後のチャンクが IEND（0バイト）で，その後にデータが無い．</li>
<li>未知の必須チャンク（種類の1文字目が大文字で，IHDR，PLTE，IDAT，IEND 以外）は不正とする．未知の補助チャンクは許可する．</li>
<li>IHDR の幅・高さ（1～lim->max_dim），ビット深度と色の種類の組み合わせ，圧縮・フィルタ・インターレースの方式．</li>
<li>PLTE（色の種類 3 では必須で，個数は 2^ビット深度 以下．0, 4 では不可．IDAT より前），IDAT は連続し，1個以上．</li>
<li>IDAT の zlib データを（一時領域だけで）解凍し，各行のフィルタの種類と，解凍後の大きさ（lim->max_raw 以下）が画像の大きさと
  一致し，zlib データが完結していること．zlib データの終わりの後の IDAT は，長さ 0 の場合だけ許可する．</li>
<li>パレットの色番号の範囲は検査しない（check_png_by_libpng() で検査する）．</li>
</ul>

@param  data  PNG ファイルのデータ（全体）．
@param  size  data の大きさ．
@param  lim   制限値．NULL の場合は既定値．
@retval TRUE   正しい．
@retval FALSE  不正，または zlib が無効（DISABLE_ZLIB）．
*/
int  check_png_structure(const unsigned char* data, size_t size, const PNGCheckLimit* lim)
{
#ifdef DISABLE_ZLIB
    UNUSED(data);
    UNUSED(size);
    UNUSED(lim);
    return FALSE;
#else
    static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    PNGCheckLimit def;
    lim = _png_limit(lim, &def);
    const unsigned char* d = data;
    size_t n = size;
    if (d==NULL || n<8 || memcmp(d, sig, 8)!=0) return FALSE;

    // 行の大きさ（インターレースの場合はパス毎）
    uint64_t rows[7], rowlen[7];            // パス毎の行数と 1行のバイト数（フィルタの1バイトを含む）
    size_t   npass = 0;
    uint64_t expect = 0;
    int  ctype  = -1;
    int  pdepth = 0;                        // ビット深度
    int  ihdr = FALSE, plte = FALSE, idat = FALSE, idat_end = FALSE, iend = FALSE, zend = FALSE;
    z_stream zs;
    memset(&zs, 0, sizeof(zs));
    int  zinit = FALSE, ok = TRUE;
    uint64_t got = 0;
    size_t pass = 0;
    uint64_t row = 0, off = 0;              // 現在のパス・行・行内の位置
    unsigned char* out = (unsigned char*)malloc(65536);
    if (out==NULL) return FALSE;

    size_t pos = 8;
    while (ok && pos<n) {
        if (n - pos < 12) { ok = FALSE; break;}
        uint32_t len = _be32u(&d[pos]);
        if (len>0x7fffffffu || (size_t)len > n - pos - 12) { ok = FALSE; break;}
        const unsigned char* type = &d[pos + 4];
        const unsigned char* cdat = &d[pos + 8];
        int k;
        for (k=0; k<4; k++) {
            if (!((type[k]>='A' && type[k]<='Z') || (type[k]>='a' && type[k]<='z'))) ok = FALSE;
        }
        if (!ok) break;
        uLong crc = crc32(0L, Z_NULL, 0);
        crc = crc32(crc, type, (uInt)len + 4);
        if ((uint32_t)crc!=_be32u(cdat + len)) { ok = FALSE; break;}

        int is_idat = (memcmp(type, "IDAT", 4)==0);
        if (idat && !is_idat) idat_end = TRUE;
        if (!ihdr) {
            if (memcmp(type, "IHDR", 4)!=0 || len!=13) { ok = FALSE; break;}
            uint32_t w = _be32u(cdat), h = _be32u(cdat + 4);
            int depth = cdat[8], cmp = cdat[10], flt = cdat[11], itl = cdat[12];
            ctype  = cdat[9];
            pdepth = depth;
            int ch = 0;
            switch (ctype) {
              case 0: ch = 1; ok = (depth==1 || depth==2 || depth==4 || depth==8 || depth==16); break;
              case 2: ch = 3; ok = (depth==8 || depth==16); break;
              case 3: ch = 1; ok = (depth==1 || depth==2 || depth==4 || depth==8); break;
              case 4: ch = 2; ok = (depth==8 || depth==16); break;
              case 6: ch = 4; ok = (depth==8 || depth==16); break;
              default: ok = FALSE; break;
            }
            if (!ok || w==0 || h==0 || w>lim->max_dim || h>lim->max_dim || cmp!=0 || flt!=0 || (itl!=0 && itl!=1)) { ok = FALSE; break;}
            uint64_t bits = (uint64_t)ch*(uint64_t)depth;
            static const int sr[7] = {0, 0, 4, 0, 2, 0, 1}, sc[7] = {0, 4, 0, 2, 0, 1, 0};
            static const int ir[7] = {8, 8, 8, 4, 4, 2, 2}, ic[7] = {8, 8, 4, 4, 2, 2, 1};
            int np = (itl==0) ? 1 : 7;
            int p;
            for (p=0; p<np; p++) {
                uint64_t pw = w, ph = h;
                if (itl!=0) {
                    pw = (w>(uint32_t)sc[p]) ? ((uint64_t)w - sc[p] + ic[p] - 1)/ic[p] : 0;
                    ph = (h>(uint32_t)sr[p]) ? ((uint64_t)h - sr[p] + ir[p] - 1)/ir[p] : 0;
                }
                if (pw==0 || ph==0) continue;
                uint64_t rl = 1 + (pw*bits + 7)/8;
                // w, h < 2^32 なので pw*bits < 2^38，ph*rl < 2^70 にはならないよう個別に検査する
                if (rl>(uint64_t)(-1)/ph) { ok = FALSE; break;}
                rows[npass]   = ph;
                rowlen[npass] = rl;
                npass++;
                if (ph*rl>(uint64_t)(-1) - expect) { ok = FALSE; break;}
                expect += ph*rl;
            }
            if (!ok || expect==0 || expect>lim->max_raw) { ok = FALSE; break;}
            if (inflateInit(&zs)!=Z_OK) { ok = FALSE; break;}
            zinit = TRUE;
            ihdr  = TRUE;
        }
        else if (memcmp(type, "IHDR", 4)==0) { ok = FALSE; break;}
        else if (!(type[0] & 0x20) && memcmp(type, "PLTE", 4)!=0 && !is_idat && memcmp(type, "IEND", 4)!=0) { ok = FALSE; break;}    // 未知の必須チャンク
        else if (memcmp(type, "IEND", 4)==0) {
            if (len!=0) ok = FALSE;
            iend = TRUE;
            pos += 12;
            break;
        }
        else if (memcmp(type, "PLTE", 4)==0) {
            if (plte || idat || ctype==0 || ctype==4 || len==0 || len%3!=0 || len>768) { ok = FALSE; break;}
            if (ctype==3 && len/3 > (1u<<pdepth)) { ok = FALSE; break;}    // ビット深度に対して過大なパレット
            plte = TRUE;
        }
        else if (is_idat) {
            if (idat_end || (ctype==3 && !plte)) { ok = FALSE; break;}      // IDAT は連続すること
            if (zend) {                                                     // zlib データの終わりの後の IDAT は，長さ 0 の場合だけ許可する
                if (len!=0) { ok = FALSE; break;}
                pos += 12;
                continue;
            }
            idat = TRUE;
            zs.next_in  = (Bytef*)cdat;
            zs.avail_in = (uInt)len;
            while (ok && zs.avail_in>0) {
                zs.next_out  = out;
                zs.avail_out = 65536;
                int zr = inflate(&zs, Z_NO_FLUSH);
                size_t produced = 65536 - zs.avail_out;
                if (zr!=Z_OK && zr!=Z_STREAM_END) { ok = FALSE; break;}
                if ((uint64_t)produced > expect - got) { ok = FALSE; break;}    // 画像の大きさを超える
                // 各行の先頭のフィルタの種類（0～4）
                size_t q = 0;
                while (q<produced) {
                    if (off==0 && out[q]>4) { ok = FALSE; break;}
                    uint64_t step = rowlen[pass] - off;
                    if (step>(uint64_t)(produced - q)) step = produced - q;
                    q   += (size_t)step;
                    off += step;
                    if (off==rowlen[pass]) {
                        off = 0;
                        if (++row==rows[pass]) { row = 0; pass++;}
                        if (pass>=npass && q<produced) { ok = FALSE; break;}
                    }
                }
                got += produced;
                if (zr==Z_STREAM_END) {
                    zend = TRUE;
                    if (zs.avail_in>0) ok = FALSE;      // zlib データの後に余分なデータ
                    break;
                }
                if (produced==0 && zr==Z_OK && zs.avail_in>0 && zs.avail_out>0) { ok = FALSE; break;}   // 進まない
            }
        }
        pos += 12 + (size_t)len;
    }
    if (zinit) inflateEnd(&zs);
    free(out);
    return (ok && ihdr && idat && iend && zend && got==expect && pos==n) ? TRUE : FALSE;
#endif
}



///////////////////////////////////////////////////////////////////////////////////////////////
// libpng による検証
//

#ifdef ENABLE_PNG

// libpng によるメモリ上の PNG の読み込み
//
// メモリの上限
// - 検査に不要な補助チャンク（tEXt，zTXt，iTXt，iCCP，sPLT 等．IHDR，PLTE，tRNS，IDAT，IEND 以外の全て）と未知のチャンクは，
//   png_set_keep_unknown_chunks(PNG_HANDLE_CHUNK_NEVER, NULL, -1) で展開も保持もせずに読み飛ばす（CRC は libpng が確認する）．
// - libpng（と libpng が使う zlib）の確保する領域は，専用のメモリ確保関数で合計を lim->max_alloc 以下に制限する．
//   上限を超える確保は失敗させる（libpng のエラーとなり，不正な画像として扱う）．
// - 行の一時領域（row）は libpng の確保関数を使わずに確保し，状態の構造体（ヒープ）に置く．
//
// setjmp/longjmp
// - longjmp の後で参照する状態（行の一時領域，確保量等）は，setjmp() の前にヒープに確保した構造体に置く
//   （setjmp() の後で値を変更した非 volatile の自動変数は，longjmp の後で不定となるため）．
// - C++ としてコンパイルする場合も，setjmp() から longjmp() までの間では自明でないデストラクタを持つオブジェクトを使わない．
//

#ifndef PNG_USER_MEM_SUPPORTED
  #error "libpng with PNG_USER_MEM_SUPPORTED is required (the memory limit of the PNG check)"
#endif

typedef struct _png_check_state
{
    const unsigned char* data;
    size_t size;
    size_t pos;
    int    warned;              ///< libpng の警告（警告も不正として扱う）
    unsigned char* row;         ///< 行の一時領域（longjmp の後で解放する）
    size_t mem_total;           ///< libpng が確保中の領域の合計
    size_t mem_peak;            ///< mem_total の最大値（試験用）
    size_t mem_max;             ///< 確保の上限
    int    mem_over;            ///< 上限を超える確保を拒否した
    int    mem_fail;            ///< malloc() が失敗した（read_png_fp_limit() でメモリのエラーとする）
} _PNGCheckState;

/// 確保した領域の先頭に置く大きさ（後に続く領域の境界を合わせる）
typedef union _png_check_mem_head
{
    size_t      size;
    long double align_ld;
    void*       align_ptr;
    long long   align_ll;
} _PNGCheckMemHead;


static png_voidp  _png_check_malloc(png_structp png, png_alloc_size_t size)
{
    _PNGCheckState* m = (_PNGCheckState*)png_get_mem_ptr(png);
    if (m==NULL || size==0) return NULL;
    if (m->mem_total > m->mem_max || (size_t)size > m->mem_max - m->mem_total) {
        m->mem_over = TRUE;
        return NULL;
    }
    if ((size_t)size > ((size_t)-1) - sizeof(_PNGCheckMemHead)) {
        m->mem_over = TRUE;
        return NULL;
    }
    _PNGCheckMemHead* head = (_PNGCheckMemHead*)malloc(sizeof(_PNGCheckMemHead) + (size_t)size);
    if (head==NULL) {
        m->mem_fail = TRUE;
        return NULL;
    }
    head->size = (size_t)size;
    m->mem_total += (size_t)size;
    if (m->mem_total > m->mem_peak) m->mem_peak = m->mem_total;
    return (png_voidp)(head + 1);
}


static void  _png_check_free(png_structp png, png_voidp ptr)
{
    if (ptr==NULL) return;
    _PNGCheckMemHead* head = (_PNGCheckMemHead*)ptr - 1;
    _PNGCheckState* m = (_PNGCheckState*)png_get_mem_ptr(png);
    if (m!=NULL && head->size <= m->mem_total) m->mem_total -= head->size;
    free(head);
}


static void  _png_check_read(png_structp png, png_bytep out, png_size_t len)
{
    _PNGCheckState* m = (_PNGCheckState*)png_get_io_ptr(png);
    if (m==NULL || len > m->size - m->pos) png_error(png, "read beyond the end of the data");
    memcpy(out, m->data + m->pos, len);
    m->pos += len;
}


static void  _png_check_error(png_structp png, png_const_charp msg)
{
    UNUSED(msg);
    png_longjmp(png, 1);
}


static void  _png_check_warning(png_structp png, png_const_charp msg)
{
    UNUSED(msg);
    _PNGCheckState* m = (_PNGCheckState*)png_get_error_ptr(png);
    if (m!=NULL) m->warned = TRUE;
}

#endif  // ENABLE_PNG


/**
int  png_libpng_check_enabled(void)

check_png_by_libpng() が有効（ENABLE_PNG でコンパイルされている）か．

@retval TRUE   有効
@retval FALSE  無効
*/
int  png_libpng_check_enabled(void)
{
#ifdef ENABLE_PNG
    return TRUE;
#else
    return FALSE;
#endif
}


/**
int  check_png_by_libpng(const unsigned char* data, size_t size, const PNGCheckLimit* lim, size_t* peak)

libpng で PNG を最後まで読んで検証する（行単位．画像全体の領域は確保しない）．
<ul>
<li>libpng の致命的エラー（未知の必須チャンク，CRC，画像データの過不足等）と警告（benign error を含む）は全て不正とする．</li>
<li>幅・高さの上限は lim->max_dim（png_set_user_limits()），補助チャンク1個の展開の上限は lim->max_chunk，
  libpng が確保する領域の合計の上限は lim->max_alloc．</li>
<li>IHDR，PLTE，tRNS，IDAT，IEND 以外のチャンクは展開せずに読み飛ばす．</li>
<li>色の種類 3（パレット）は，全ての画素の色番号がパレットの個数未満であることを確認する．</li>
<li>png_read_end() で IDAT の後のチャンクまで読む．</li>
<li>先に check_png_structure() で構造を検査しておくこと（check_png_data()）．</li>
</ul>

@param  data  PNG ファイルのデータ（全体）．
@param  size  data の大きさ．
@param  lim   制限値．NULL の場合は既定値．
@param[out] peak  NULL でなければ libpng が確保した領域の合計の最大値（試験用）．
@retval TRUE   正しい．
@retval FALSE  不正，メモリの確保の失敗，または libpng が無効（ENABLE_PNG でない）．
*/
int  check_png_by_libpng(const unsigned char* data, size_t size, const PNGCheckLimit* lim, size_t* peak)
{
    if (peak!=NULL) *peak = 0;
#ifndef ENABLE_PNG
    UNUSED(data);
    UNUSED(size);
    UNUSED(lim);
    return FALSE;
#else
    // 制限値は setjmp() の前に複製し，以後変更しない（引数 lim は変更しない）
    PNGCheckLimit lm;
    if (lim!=NULL) lm = *lim;
    else           png_init_check_limit(&lm);
    if (data==NULL || size==0) return FALSE;

    // longjmp の後で参照する状態はヒープに置く（ポインタ m は setjmp() の後で変更しない）
    _PNGCheckState* const m = (_PNGCheckState*)calloc(1, sizeof(_PNGCheckState));
    if (m==NULL) return FALSE;
    m->data    = data;
    m->size    = size;
    m->mem_max = lm.max_alloc;

    png_structp png = png_create_read_struct_2(PNG_LIBPNG_VER_STRING, (png_voidp)m, _png_check_error, _png_check_warning,
                                               (png_voidp)m, _png_check_malloc, _png_check_free);
    if (png==NULL) {
        free(m);
        return FALSE;
    }
    png_infop info = png_create_info_struct(png);
    png_infop einf = png_create_info_struct(png);
    if (info==NULL || einf==NULL) {
        png_destroy_read_struct(&png, info!=NULL ? &info : (png_infopp)NULL, einf!=NULL ? &einf : (png_infopp)NULL);
        free(m);
        return FALSE;
    }
    // png, info, einf, m は setjmp() の後で変更しない
    if (setjmp(png_jmpbuf(png))) {
        png_destroy_read_struct(&png, &info, &einf);
        if (peak!=NULL) *peak = m->mem_peak;
        if (m->row!=NULL) free(m->row);
        free(m);
        return FALSE;
    }
    png_set_read_fn(png, (png_voidp)m, _png_check_read);
    png_set_user_limits(png, lm.max_dim, lm.max_dim);
#ifdef PNG_SET_CHUNK_MALLOC_LIMIT_SUPPORTED
    png_set_chunk_malloc_max(png, (png_alloc_size_t)lm.max_chunk);
#endif
#ifdef PNG_HANDLE_AS_UNKNOWN_SUPPORTED
    // IHDR，PLTE，tRNS，IDAT，IEND 以外の既知のチャンクと未知のチャンクを読み飛ばす（未知の必須チャンクは libpng のエラー）
    png_set_keep_unknown_chunks(png, PNG_HANDLE_CHUNK_NEVER, NULL, -1);
#elif defined(PNG_SET_CHUNK_CACHE_LIMIT_SUPPORTED)
    png_set_chunk_cache_max(png, 128);      // 保持する補助チャンクの個数の上限（合計の大きさは max_alloc で制限する）
#endif
    png_read_info(png, info);

    png_uint_32 w = 0, h = 0;
    int depth = 0, ctype = 0, itl = 0;
    png_get_IHDR(png, info, &w, &h, &depth, &ctype, &itl, NULL, NULL);
    int npal = 0;
    if (ctype==PNG_COLOR_TYPE_PALETTE) {
        png_colorp pal = NULL;
        if (!png_get_PLTE(png, info, &pal, &npal) || npal<=0) png_error(png, "no palette");
    }
    int passes = png_set_interlace_handling(png);
    png_read_update_info(png, info);
    png_size_t rowbytes = png_get_rowbytes(png, info);
    if (rowbytes==0 || w==0 || h==0) png_error(png, "invalid row size");
    m->row = (unsigned char*)calloc(rowbytes, 1);
    if (m->row==NULL) png_error(png, "memory allocation error");

    int p;
    for (p=0; p<passes; p++) {
        png_uint_32 y;
        for (y=0; y<h; y++) {
            png_read_row(png, (png_bytep)m->row, NULL);
            if (ctype==PNG_COLOR_TYPE_PALETTE) {
                // 色番号（depth ビット，上位ビットから詰められている）．インターレースの場合，まだ書かれていない画素は前の値（検査済み）か 0
                png_uint_32 x;
                for (x=0; x<w; x++) {
                    uint64_t bit = (uint64_t)x*(uint64_t)depth;
                    int idx = (m->row[bit/8] >> (8 - depth - (int)(bit%8))) & ((1<<depth) - 1);
                    if (idx>=npal) png_error(png, "palette index exceeds the number of the palette entries");
                }
            }
        }
    }
    png_read_end(png, einf);

    int ok = (!m->warned && !m->mem_over) ? TRUE : FALSE;
    png_destroy_read_struct(&png, &info, &einf);
    if (peak!=NULL) *peak = m->mem_peak;
    free(m->row);
    free(m);
    return ok;
#endif
}


#ifdef ENABLE_PNG

/// read_png_fp_limit() の状態（longjmp の後で参照する．setjmp() の前にヒープに確保する）
typedef struct _png_read_state
{
    _PNGCheckState mem;         ///< libpng の確保の上限（制限付きの場合．png_get_mem_ptr() はこのメンバを指す）
    unsigned char* gp;          ///< 画像の領域
    png_bytep*     rows;        ///< 行へのポインタの配列
} _PNGReadState;

#endif


/**
int  read_png_fp_limit(FILE* fp, int sig_bytes, const PNGCheckLimit* lim, PNGReadImage* img)

ファイル fp の PNG を libpng で読み込む．画素データは libpng の PACKING（1画素 1バイト以上に展開）と STRIP_16
（16ビットを 8ビットに）の変換後の値（従来の read_png_file() / PNGImage::readData() の png_read_png() と同じ変換）．
色の種類がグレー，グレー＋アルファ，RGB，RGBA 以外（パレット等）の場合は，画像データを読まずにエラーとする．

画像の領域（幅×高さ×チャンネル数）と行へのポインタの配列は，大きさを検査した後でこの関数が確保する
（png_read_png() のように libpng に確保させない）．

制限（lim が NULL でない場合）
<ul>
<li>幅・高さが lim->max_dim を超える場合はエラー（JBXL_GRAPH_IVDDATA_ERROR）．libpng の既定の上限（1000000）も適用される．</li>
<li>画像データの大きさ（変換前の 1行のバイト数＋1（フィルタ）×高さ，および 変換後の幅×高さ×チャンネル数）が
  lim->max_raw を超える場合はエラー（JBXL_GRAPH_IVDDATA_ERROR）．</li>
<li>libpng（と zlib）が内部で確保する領域の合計は lim->max_alloc 以下（超える場合と，その確保の malloc() の失敗は
  JBXL_GRAPH_MEMORY_ERROR）．画像の領域と行へのポインタの配列は含まない（max_raw で制限される）．</li>
<li>補助チャンク 1個の展開の上限は lim->max_chunk．画像の変換に不要な補助チャンクと未知のチャンクは展開せずに読み飛ばす．</li>
<li>lim が NULL の場合は，従来と同じく libpng の既定の制限だけを使う（補助チャンクも従来どおり libpng が処理する．
  libpng の内部の確保の失敗は，従来と同じく libpng のエラー（JBXL_FILE_READ_ERROR）になる）．
  ただし，どちらの場合も大きさの検査（int とアドレスの範囲）は行う．</li>
</ul>

@param  fp         読み込むファイル．
@param  sig_bytes  呼び出し側で既に読んで確認したシグネチャのバイト数（0〜8．png_set_sig_bytes()）．
@param  lim        制限値．NULL の場合は libpng の既定の制限だけ．
@param[out] img    読み込んだ画像．エラーの場合は gp==NULL．type は，libpng のエラーの場合は 0，
                   それ以外のエラー（色の種類，大きさ，メモリ）の場合は変換後の色の種類（従来と同じ）．
@retval JBXL_NORMAL                正常．
@retval JBXL_ERROR                 libpng の初期化のエラー（lim が NULL の場合），または ENABLE_PNG でない．
@retval JBXL_GRAPH_IVDARG_ERROR    fp，img が NULL，または sig_bytes が範囲外．
@retval JBXL_FILE_READ_ERROR       libpng のエラー（壊れたファイル等）．
@retval JBXL_GRAPH_HEADER_ERROR    大きさが不正（int で表現できない，1行のバイト数が幅×チャンネル数でない）．
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外の色の種類．
@retval JBXL_GRAPH_IVDDATA_ERROR   lim の大きさの制限を超える．
@retval JBXL_GRAPH_MEMORY_ERROR    メモリの確保の失敗，または lim->max_alloc を超える（lim を指定した場合は，libpng の初期化
                                   （png_create_read_struct_2()，png_create_info_struct()）での上限の超過と確保の失敗を含む）．
*/
int  read_png_fp_limit(FILE* fp, int sig_bytes, const PNGCheckLimit* lim, PNGReadImage* img)
{
    if (img!=NULL) memset(img, 0, sizeof(PNGReadImage));
#ifndef ENABLE_PNG
    UNUSED(fp);
    UNUSED(sig_bytes);
    UNUSED(lim);
    return JBXL_ERROR;
#else
    if (fp==NULL || img==NULL || sig_bytes<0 || sig_bytes>8) return JBXL_GRAPH_IVDARG_ERROR;

    // 制限値は setjmp() の前に複製し，以後変更しない
    const int limited = (lim!=NULL) ? TRUE : FALSE;
    PNGCheckLimit lm;
    if (limited) lm = *lim;
    else         memset(&lm, 0, sizeof(lm));

    // longjmp の後で参照する状態はヒープに置く（ポインタ st は setjmp() の後で変更しない．
    // 最適化による -Wclobbered の誤検出を避けるため volatile にする）
    _PNGReadState* const volatile st = (_PNGReadState*)calloc(1, sizeof(_PNGReadState));
    if (st==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    st->mem.mem_max = lm.max_alloc;

    png_structp png = NULL;
    if (limited) png = png_create_read_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, (png_voidp)&st->mem, _png_check_malloc, _png_check_free);
    else         png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    // 初期化の確保の失敗：制限付きでは，確保の上限の超過と malloc() の失敗を JBXL_GRAPH_MEMORY_ERROR にする
    // （フラグは st を解放する前に取得する）．制限なしは従来どおり JBXL_ERROR．
    if (png==NULL) {
        int err = (limited && (st->mem.mem_over || st->mem.mem_fail)) ? JBXL_GRAPH_MEMORY_ERROR : JBXL_ERROR;
        free(st);
        return err;
    }
    png_infop info = png_create_info_struct(png);
    if (info==NULL) {
        png_destroy_read_struct(&png, NULL, NULL);
        int err = (limited && (st->mem.mem_over || st->mem.mem_fail)) ? JBXL_GRAPH_MEMORY_ERROR : JBXL_ERROR;
        free(st);
        return err;
    }
    // png, info, st は setjmp() の後で変更しない．libpng のエラー（png_error()）はここに戻る
    if (setjmp(png_jmpbuf(png))) {
        int err = (st->mem.mem_over || st->mem.mem_fail) ? JBXL_GRAPH_MEMORY_ERROR : JBXL_FILE_READ_ERROR;
        img->type = 0;      // 従来（png_read_png() のエラー）と同じく色の種類は設定しない
        png_destroy_read_struct(&png, &info, NULL);
        if (st->rows!=NULL) free(st->rows);
        if (st->gp!=NULL)   free(st->gp);
        free(st);
        return err;
    }

    png_init_io(png, fp);
    png_set_sig_bytes(png, sig_bytes);
    if (limited) {
#ifdef PNG_SET_CHUNK_MALLOC_LIMIT_SUPPORTED
        png_set_chunk_malloc_max(png, (png_alloc_size_t)lm.max_chunk);
#endif
#ifdef PNG_HANDLE_AS_UNKNOWN_SUPPORTED
        // 画像の変換に不要な補助チャンクと未知のチャンクを展開せずに読み飛ばす（未知の必須チャンクは libpng のエラー）
        png_set_keep_unknown_chunks(png, PNG_HANDLE_CHUNK_NEVER, NULL, -1);
#elif defined(PNG_SET_CHUNK_CACHE_LIMIT_SUPPORTED)
        png_set_chunk_cache_max(png, 128);
#endif
    }
    png_read_info(png, info);

    int ret = JBXL_NORMAL;
    png_uint_32 width  = png_get_image_width (png, info);
    png_uint_32 height = png_get_image_height(png, info);
    if (limited) {
        uint64_t raw = (uint64_t)png_get_rowbytes(png, info) + 1;   // 変換前の 1行（フィルタのバイトを含む）
        if (width>lm.max_dim || height>lm.max_dim || raw > lm.max_raw/((uint64_t)height + (height==0))) {
            ret = JBXL_GRAPH_IVDDATA_ERROR;
        }
    }
    int channels = 0;
    if (ret==JBXL_NORMAL) {
        png_set_packing(png);           // PNG_TRANSFORM_PACKING
        png_set_strip_16(png);          // PNG_TRANSFORM_STRIP_16
        png_set_interlace_handling(png);
        png_read_update_info(png, info);
        channels  = png_get_channels(png, info);
        img->type = png_get_color_type(png, info);
    }

    if (ret!=JBXL_NORMAL) {
        // 制限を超える（画像データは読まない）
    }
    else if (img->type!=PNG_COLOR_TYPE_GRAY && img->type!=PNG_COLOR_TYPE_GA &&
        img->type!=PNG_COLOR_TYPE_RGB  && img->type!=PNG_COLOR_TYPE_RGBA) {
        ret = JBXL_GRAPH_IVDCOLOR_ERROR;
    }
    // 大きさ: 画素数×チャンネル数が int の範囲，1行が幅×チャンネル数，行へのポインタの配列が size_t の範囲
    else if (width==0 || height==0 || channels<=0 || channels>4 ||
             width>(png_uint_32)(INT_MAX/channels) || height>(png_uint_32)(INT_MAX/((int)width*channels)) ||
             png_get_rowbytes(png, info)!=(size_t)width*channels || (unsigned long long)height*sizeof(png_bytep)>(unsigned long long)((size_t)-1)) {
        ret = JBXL_GRAPH_HEADER_ERROR;
    }
    else if (limited && (uint64_t)width*height*channels > lm.max_raw) {
        ret = JBXL_GRAPH_IVDDATA_ERROR;
    }
    else {
        size_t row = (size_t)width*channels;
        st->gp   = (unsigned char*)malloc(row*height);
        st->rows = (png_bytep*)malloc(sizeof(png_bytep)*height);
        if (st->gp==NULL || st->rows==NULL) {
            ret = JBXL_GRAPH_MEMORY_ERROR;
        }
        else {
            png_uint_32 y;
            for (y=0; y<height; y++) st->rows[y] = st->gp + row*y;
            png_read_image(png, st->rows);
            png_read_end(png, info);
            img->xs  = (int)width;
            img->ys  = (int)height;
            img->col = channels;
            img->gp  = st->gp;
            st->gp   = NULL;
        }
    }

    png_destroy_read_struct(&png, &info, NULL);
    if (st->rows!=NULL) free(st->rows);
    if (st->gp!=NULL)   free(st->gp);
    free(st);
    return ret;
#endif
}


/**
int  check_png_data(const unsigned char* data, size_t size, const PNGCheckLimit* lim)

PNG を検証する．check_png_structure() の後，libpng が有効なら check_png_by_libpng() で最後まで読む．

@param  data  PNG のデータ
@param  size  data の長さ（バイト）
@param  lim   検証の制限値．NULL の場合は既定値を使う
@retval TRUE   正しい．
@retval FALSE  不正．
*/
int  check_png_data(const unsigned char* data, size_t size, const PNGCheckLimit* lim)
{
    if (!check_png_structure(data, size, lim)) return FALSE;
#ifdef ENABLE_PNG
    if (!check_png_by_libpng(data, size, lim, NULL)) return FALSE;
#endif
    return TRUE;
}



///////////////////////////////////////////////////////////////////////////////////////////////
// TGA
//

/**
int  check_tga_data(const unsigned char* data, size_t size)

TGA の構造を検査する．カラーマップ無しの種類 2, 3（非圧縮），10, 11（RLE 圧縮），幅・高さ > 0．
ビット数は，True Color（2, 10）が 16/24/32，Grayscale（3, 11）が 8/16（グレー＋アルファ．JunkBox_Lib の TGA 出力と同じ）．
非圧縮は画素データの大きさ，RLE は全てのパケットの範囲と画素数を確認する．サイズの計算は uint64_t で行う．
画素データの後のデータ（TGA 2.0 の拡張領域・フッタ等）は許可する．

@param  data  TGA のデータ
@param  size  data の長さ（バイト）
@retval TRUE   正しい．
@retval FALSE  不正．
*/
int  check_tga_data(const unsigned char* data, size_t size)
{
    const unsigned char* d = data;
    size_t n = size;
    if (d==NULL || n<18) return FALSE;
    unsigned int idlen = d[0];
    unsigned int cmap  = d[1];
    unsigned int kind  = d[2];
    uint64_t xs = (uint64_t)d[12] | ((uint64_t)d[13]<<8);
    uint64_t ys = (uint64_t)d[14] | ((uint64_t)d[15]<<8);
    unsigned int bpp = d[16];
    if (cmap!=0 || xs==0 || ys==0) return FALSE;
    if (kind==2 || kind==10) {              // True Color
        if (bpp!=16 && bpp!=24 && bpp!=32) return FALSE;
    }
    else if (kind==3 || kind==11) {         // Grayscale
        if (bpp!=8 && bpp!=16) return FALSE;
    }
    else return FALSE;
    size_t pos = 18 + (size_t)idlen;
    if (pos>n) return FALSE;
    uint64_t pixels = xs*ys;                // <= 65535*65535
    uint64_t pbytes = bpp/8;
    uint64_t rest = (uint64_t)(n - pos);
    if (kind==2 || kind==3) return (pixels*pbytes <= rest) ? TRUE : FALSE;     // 非圧縮

    uint64_t cnt = 0;                       // RLE
    while (cnt<pixels) {
        if (pos>=n) return FALSE;
        unsigned int c = d[pos++];
        uint64_t k = (uint64_t)(c & 0x7f) + 1;
        if (k>pixels - cnt) return FALSE;   // 画素数を超えるパケット
        uint64_t need = (c & 0x80) ? pbytes : k*pbytes;
        if (need>(uint64_t)(n - pos)) return FALSE;
        pos += (size_t)need;
        cnt += k;
    }
    return TRUE;
}



///////////////////////////////////////////////////////////////////////////////////////////////
// 画素
//

/**
int  image_plane_has_value_except(const unsigned char* plane, size_t num, unsigned char value)

画素の成分の平面（num 個の 1バイトの値）に value 以外の値があるか．
アルファ成分の平面に不透明値（255）以外があるか（透明・半透明の画素があるか）の判定等に使う．

@param  plane  成分の平面の先頭．
@param  num    画素数．
@param  value  比べる値．
@retval TRUE   value 以外の値がある．
@retval FALSE  全て value，または plane が NULL か num が 0．
*/
int  image_plane_has_value_except(const unsigned char* plane, size_t num, unsigned char value)
{
    if (plane==NULL) return FALSE;
    size_t i;
    for (i=0; i<num; i++) {
        if (plane[i]!=value) return TRUE;
    }
    return FALSE;
}

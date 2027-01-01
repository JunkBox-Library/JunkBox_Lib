/**
@brief    libjpeg を使った JPEG 画像の読み込みと書き出し，WSGraph・BSGraph との変換 (C 言語用)
@file
@version  0.9
@date     2009/03/08
@author   Fumi.Iseki (C)

書き出しはファイルとメモリに対応する．ENABLE_JPEG が定義されている場合だけ有効になる．

@attention
this software is based in part on the work of the Independent JPEG Group. http://www.ijg.org/
*/

#include <limits.h>
#include <stdint.h>
#include <setjmp.h>
#include "jpeg_tool.h"
#include "jbxl_state.h"

// C++ (g++) でコンパイルする場合 (C++Lib/GraphLib)．tools.h の freeNull() は C の場合だけ定義される
#ifdef CPLUSPLUS
    #ifndef freeNull
        #define freeNull(p)  {if((p)!=NULL) free(p); (p)=NULL;}
    #endif
#endif


#ifdef  ENABLE_JPEG


typedef struct {
    struct jpeg_error_mgr base;
    jmp_buf failure;
} JPEGError;


static void jpeg_fail(j_common_ptr codec)
{
    JPEGError* error = (JPEGError*)codec->err;
    longjmp(error->failure, 1);
}


/**
JPEGImage  read_jpeg_file(const char* fname)

JPEGファイルを読み込んで，JPEGImage構造体へデータを格納する．

@param  fname  読み込むファイル名

@return JPEGImage データ．gp==NULL の場合，@b state に情報が入る．
@retval JBXL_GRAPH_OPFILE_ERROR @b state: ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR @b state: 不正ファイル（JPEGファイルでない？）
@retval JBXL_GRAPH_MEMORY_ERROR @b state: メモリエラー
*/
JPEGImage  read_jpeg_file(const char* fname)
{
    JPEGImage result = {0};
    result.state = JBXL_GRAPH_OPFILE_ERROR;
    if (fname==NULL) return result;
    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) return result;

    struct jpeg_decompress_struct* codec = (struct jpeg_decompress_struct*)calloc(1, sizeof(*codec));
    JPEGImage* image = (JPEGImage*)calloc(1, sizeof(*image));
    if (codec==NULL || image==NULL) {
        free(codec);
        free(image);
        fclose(fp);
        result.state = JBXL_GRAPH_MEMORY_ERROR;
        return result;
    }

    JPEGError error;
    codec->err = jpeg_std_error(&error.base);
    error.base.error_exit = jpeg_fail;
    if (setjmp(error.failure)) {
        free_JPEGImage(image);
        image->state = JBXL_GRAPH_HEADER_ERROR;
        goto done;
    }
    jpeg_create_decompress(codec);
    jpeg_stdio_src(codec, fp);
    jpeg_read_header(codec, TRUE);
    jpeg_start_decompress(codec);
    if (codec->output_width>INT_MAX || codec->output_height>INT_MAX) {
        image->state = JBXL_GRAPH_IVDARG_ERROR;
        goto done;
    }

    *image = make_JPEGImage((int)codec->output_width, (int)codec->output_height, codec->output_components);
    if (image->gp==NULL) goto done;
    while (codec->output_scanline<codec->output_height) {
        if (jpeg_read_scanlines(codec, image->img+codec->output_scanline, 1)!=1) jpeg_fail((j_common_ptr)codec);
    }
    jpeg_finish_decompress(codec);

done:
    jpeg_destroy_decompress(codec);
    fclose(fp);
    result = *image;
    free(image);
    free(codec);
    return result;
}


typedef struct {
    struct jpeg_destination_mgr base;
    unsigned char* data;
    size_t capacity;
} JPEGMemory;


static void jpeg_memory_init(j_compress_ptr codec)
{
    JPEGMemory* memory = (JPEGMemory*)codec->dest;
    memory->base.next_output_byte = memory->data;
    memory->base.free_in_buffer = memory->capacity;
}


static boolean jpeg_memory_grow(j_compress_ptr codec)
{
    JPEGMemory* memory = (JPEGMemory*)codec->dest;
    size_t old_size = memory->capacity;
    if (old_size>SIZE_MAX/2 || old_size>ULONG_MAX/2) jpeg_fail((j_common_ptr)codec);
    unsigned char* data = (unsigned char*)realloc(memory->data, old_size*2);
    if (data==NULL) jpeg_fail((j_common_ptr)codec);
    memory->data = data;
    memory->capacity = old_size*2;
    memory->base.next_output_byte = data+old_size;
    memory->base.free_in_buffer = old_size;
    return TRUE;
}


static void jpeg_memory_finish(j_compress_ptr codec)
{
    UNUSED(codec);
}


static int jpeg_encode(JPEGImage* image, int quality, FILE* fp, JPEGMemory* memory)
{
    struct jpeg_compress_struct* codec = (struct jpeg_compress_struct*)calloc(1, sizeof(*codec));
    if (codec==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    JPEGError error;
    codec->err = jpeg_std_error(&error.base);
    error.base.error_exit = jpeg_fail;
    if (setjmp(error.failure)) {
        jpeg_destroy_compress(codec);
        free(codec);
        return JBXL_GRAPH_ERROR;
    }
    jpeg_create_compress(codec);
    if (fp!=NULL) jpeg_stdio_dest(codec, fp);
    else codec->dest = &memory->base;

    codec->image_width = image->xs;
    codec->image_height = image->ys;
    codec->input_components = image->col;
    codec->in_color_space = image->col==1 ? JCS_GRAYSCALE : JCS_RGB;
    jpeg_set_defaults(codec);
    jpeg_set_quality(codec, Max(0, Min(100, quality)), TRUE);
    jpeg_start_compress(codec, TRUE);
    while (codec->next_scanline<codec->image_height) {
        if (jpeg_write_scanlines(codec, image->img+codec->next_scanline, 1)!=1) jpeg_fail((j_common_ptr)codec);
    }
    jpeg_finish_compress(codec);
    jpeg_destroy_compress(codec);
    free(codec);
    return 0;
}


static int jpeg_check_image(const JPEGImage* image)
{
    if (image==NULL || image->xs<=0 || image->ys<=0) return JBXL_GRAPH_IVDARG_ERROR;
    if (image->col!=1 && image->col!=3) return JBXL_GRAPH_IVDCOLOR_ERROR;
    if (image->gp==NULL || image->img==NULL) return JBXL_GRAPH_NODATA_ERROR;
    return 0;
}


/**
int  write_jpeg_file(const char* fname, JPEGImage* jp, int qulty)

jp の画像データを fnameに書き出す．

@param  fname  ファイル名
@param  jp     保存する JPEGデータ
@param  qulty  保存のクオリティ 0-100  100が最高画質

@retval 0                          正常終了
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR    不正ファイル（JPEGファイルでない？）
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    jp にデータが無い
@retval JBXL_GRAPH_IVDARH_ERROR    ファイル名が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル数（現在の所チャンネル数は 1か 3のみをサポート）
*/
int  write_jpeg_file(const char* fname, JPEGImage* jp, int qulty)
{
    if (fname==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    int result = jpeg_check_image(jp);
    if (result<0) return result;
    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) return JBXL_GRAPH_OPFILE_ERROR;
    result = jpeg_encode(jp, qulty, fp, NULL);
    if (fclose(fp)!=0 && result==0) result = JBXL_GRAPH_ERROR;
    return result;
}


/**
int  write_jpeg_mem(unsigned char** buf, unsigned long* len, JPEGImage* jp, int qulty)

jp の画像データを *bufに書き出す．*bufは要 free

@param[out]  buf    画像データが格納される．要 free
@param[out]  len    buf の長さ（Byte）が格納される．
@param       jp     保存する JPEGデータ
@param       qulty  保存のクオリティ 0〜100  100が最高画質

@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR    不正ファイル（JPEGファイルでない？）
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    jp にデータが無い
@retval JBXL_GRAPH_IVDARG_ERROR    buf が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル数（現在の所チャンネル数は 1か 3のみをサポート）
*/
int  write_jpeg_mem(unsigned char** buf, unsigned long* len, JPEGImage* jp, int qulty)
{
    if (buf==NULL || len==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    *buf = NULL;
    *len = 0;
    int result = jpeg_check_image(jp);
    if (result<0) return result;
    JPEGMemory memory = {0};
    memory.capacity = 4096;
    memory.data = (unsigned char*)malloc(memory.capacity);
    if (memory.data==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    memory.base.init_destination = jpeg_memory_init;
    memory.base.empty_output_buffer = jpeg_memory_grow;
    memory.base.term_destination = jpeg_memory_finish;

    result = jpeg_encode(jp, qulty, NULL, &memory);
    if (result<0) free(memory.data);
    else {
        *buf = memory.data;
        *len = (unsigned long)(memory.capacity-memory.base.free_in_buffer);
    }
    return result;
}


/**
WSGraph  JPEGImage2WSGraph(JPEGImage jp)

JPEGデータをチャンネル分解して，WSGraphに格納する．

@param  jp  JPEG 画像データ．変更しない
@return 成分ごとに z方向の面に分けた画像 (zs = jp.col)．要 free_WSGraph()．失敗した場合は gp が NULL で，state にエラー番号が入る
*/
WSGraph  JPEGImage2WSGraph(JPEGImage jp)
{
    WSGraph vp;
    int  i, j, k, yp, zp;

    memset(&vp, 0, sizeof(WSGraph));
    if (jp.gp==NULL || jp.img==NULL) {
        vp.state = JBXL_GRAPH_NODATA_ERROR;
        return vp;
    }

    vp = make_WSGraph(jp.xs, jp.ys, jp.col);
    if (vp.gp==NULL) return vp;
    
    for (k=0; k<jp.col; k++) {
        zp = k*jp.xs*jp.ys;
        for (j=0; j<jp.ys; j++) {
            yp = zp + j*jp.xs;
            for (i=0; i<jp.xs; i++) {
                vp.gp[yp + i] = (sWord)(jp.img[j][i*jp.col + k]);   // チャンネルに分解
            }
        }
    }

    vp.state = JBXL_NORMAL;
    return vp;
}


/**
BSGraph  JPEGImage2BSGraph(JPEGImage jp)

JPEGデータをチャンネル分解して，BSGraphに格納する．

@param  jp  JPEG 画像データ．変更しない
@return 成分ごとに z方向の面に分けた画像 (zs = jp.col)．要 free_BSGraph()．失敗した場合は gp が NULL で，state にエラー番号が入る
*/
BSGraph  JPEGImage2BSGraph(JPEGImage jp)
{
    BSGraph vp;
    int  i, j, k, yp, zp;

    memset(&vp, 0, sizeof(BSGraph));
    if (jp.gp==NULL || jp.img==NULL) {
        vp.state = JBXL_GRAPH_NODATA_ERROR;
        return vp;
    }

    vp = make_BSGraph(jp.xs, jp.ys, jp.col);
    if (vp.gp==NULL) return vp;
    
    for (k=0; k<jp.col; k++) {
        zp = k*jp.xs*jp.ys;
        for (j=0; j<jp.ys; j++) {
            yp = zp + j*jp.xs;
            for (i=0; i<jp.xs; i++) {
                vp.gp[yp + i] = (uByte)(jp.img[j][i*jp.col + k]);   // チャンネルに分解
            }
        }
    }

    vp.state = JBXL_NORMAL;
    return vp;
}


/**
JPEGImage  WSGraph2JPEGImage(WSGraph vp)

成分ごとに z方向の面に分かれた WSGraph を，JPEG 画像データに変換する．
@param  vp  変換する画像．zs が成分の数になる．輝度値は下位 8bit だけを使用する
@return JPEG 画像データ．要 free_JPEGImage()．失敗した場合は gp が NULL で，state にエラー番号が入る
*/
JPEGImage  WSGraph2JPEGImage(WSGraph vp)
{
    JPEGImage jp;
    int  i, j, k, yp, zp;

    memset(&jp, 0, sizeof(JPEGImage));
    if (vp.gp==NULL) {
        jp.state = JBXL_GRAPH_NODATA_ERROR;
        return jp;
    }

    jp = make_JPEGImage(vp.xs, vp.ys, vp.zs);
    if (jp.gp==NULL || jp.img==NULL) return jp;

    for (k=0; k<vp.zs; k++) {
        zp = k*vp.xs*vp.ys;
        for (j=0; j<vp.ys; j++) {
            yp = zp + j*vp.xs;
            for (i=0; i<vp.xs; i++) {
                jp.img[j][i*vp.zs + k] = vp.gp[yp + i];
            }
        }
    }

    return jp;
}


/**
JPEGImage  BSGraph2JPEGImage(BSGraph vp)

成分ごとに z方向の面に分かれた BSGraph を，JPEG 画像データに変換する．
@param  vp  変換する画像．zs が成分の数になる
@return JPEG 画像データ．要 free_JPEGImage()．失敗した場合は gp が NULL で，state にエラー番号が入る
*/
JPEGImage  BSGraph2JPEGImage(BSGraph vp)
{
    JPEGImage jp;
    int  i, j, k, yp, zp;

    memset(&jp, 0, sizeof(JPEGImage));
    if (vp.gp==NULL) {
        jp.state = JBXL_GRAPH_NODATA_ERROR;
        return jp;
    }

    jp = make_JPEGImage(vp.xs, vp.ys, vp.zs);
    if (jp.gp==NULL || jp.img==NULL) return jp;

    for (k=0; k<vp.zs; k++) {
        zp = k*vp.xs*vp.ys;
        for (j=0; j<vp.ys; j++) {
            yp = zp + j*vp.xs;
            for (i=0; i<vp.xs; i++) {
                jp.img[j][i*vp.zs + k] = vp.gp[yp + i];
            }
        }
    }

    return jp;
}


/**
JPEGImage  make_JPEGImage(int xs, int ys, int col)

JPEG 画像データの領域を確保する．画素の値は初期化しない．
@param  xs   横の画素数
@param  ys   縦の画素数
@param  col  成分の数（1: グレースケール，3: RGB）．1 より小さい場合は 3 とする
@return JPEG 画像データ．要 free_JPEGImage()．失敗した場合は gp が NULL で，state にエラー番号が入る
@n      state の値: JBXL_GRAPH_IVDARG_ERROR（大きさが不正），JBXL_GRAPH_MEMORY_ERROR（メモリ不足）
*/
JPEGImage  make_JPEGImage(int xs, int ys, int col)
{
    int  j;
    JPEGImage jp;

    memset(&jp, 0, sizeof(JPEGImage));
    if (xs<=0 || ys<=0) {
        jp.state = JBXL_GRAPH_IVDARG_ERROR;
        return jp;
    }
    if (col<1) col = 3;
    if (xs>INT_MAX/col || ys>INT_MAX/(xs*col) ||
        (size_t)ys>SIZE_MAX/sizeof(JSAMPROW) || (size_t)(col*xs*ys)>SIZE_MAX/sizeof(JSAMPLE)) {
        jp.state = JBXL_GRAPH_IVDARG_ERROR;
        return jp;
    }

    jp.img = (JSAMPARRAY)malloc(sizeof(JSAMPROW)*ys);
    if (jp.img==NULL) {
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }

    jp.gp  = (JSAMPLE*)malloc(sizeof(JSAMPLE)*col*xs*ys);
    if (jp.gp==NULL) {
        freeNull(jp.img);
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }
    
    for (j=0; j<ys; j++) {
        jp.img[j] = (JSAMPROW)&jp.gp[j*col*xs];
    }

    jp.xs  = xs;
    jp.ys  = ys;
    jp.col = col;

    return jp;
}


/**
void  free_JPEGImage(JPEGImage* jp)

JPEG 画像データの領域を解放する．構造体自体は解放しない．
@param[in,out] jp  解放するデータ．NULL なら何もしない
*/
void  free_JPEGImage(JPEGImage* jp)
{
    if (jp==NULL) return;

    freeNull(jp->gp);
    freeNull(jp->img);
    
    jp->xs = jp->ys = jp->col = 0;
    return;
}



////////////////////////////////////////////////////////////////////////////////////////
// for libjpeg 6b (http://www.ijg.org/)
//
#if JPEG_LIB_VERSION < 80


/// jpeg_mem_dest() 用のコールバック．何もしない．
METHODDEF(void)  mem_init_destination(j_compress_ptr cinfo)
{
    UNUSED(cinfo);
}


/// jpeg_mem_dest() 用のコールバック．出力バッファが一杯になった時に，大きさを 2倍にする．メモリ不足なら FALSE．
METHODDEF(boolean)  mem_empty_output_buffer(j_compress_ptr cinfo)
{
    size_t nextsize;
    JOCTET * nextbuffer;
    my_mem_dest_ptr dest = (my_mem_dest_ptr)cinfo->dest;

    nextsize = dest->bufsize * 2;
    nextbuffer = (JOCTET*)malloc(nextsize);

    if (nextbuffer == NULL) return FALSE;

    memcpy(nextbuffer, dest->buffer, dest->bufsize);

    if (dest->newbuffer != NULL) free(dest->newbuffer);

    dest->newbuffer = nextbuffer;
    dest->pub.next_output_byte = nextbuffer + dest->bufsize;
    dest->pub.free_in_buffer   = dest->bufsize;
    dest->buffer  = nextbuffer;
    dest->bufsize = nextsize;

    return TRUE;
}


/// jpeg_mem_dest() 用のコールバック．出力の終わりに，バッファのアドレスと長さを呼出し側の変数に設定する．
METHODDEF(void)  mem_term_destination(j_compress_ptr cinfo)
{
    my_mem_dest_ptr dest = (my_mem_dest_ptr)cinfo->dest;

    *dest->outbuffer = dest->buffer;
    *dest->outsize   = dest->bufsize - dest->pub.free_in_buffer;
}


/**
GLOBAL(void)  jpeg_mem_dest(j_compress_ptr cinfo, unsigned char** buf, unsigned long* len)

JPEG の圧縮データの出力先をメモリにする．libjpeg の版が 8 より前（JPEG_LIB_VERSION < 80）の場合だけ定義される代用の関数．

<ul>
<li>cinfo: 圧縮用のオブジェクト</li>
<li>buf: 出力バッファ．予め確保しておく．不足した場合は別の領域に変わるので，圧縮後に *buf を調べること</li>
<li>len: *buf の大きさ．圧縮後は圧縮データの長さになる</li>
</ul>
*/
GLOBAL(void)  jpeg_mem_dest(j_compress_ptr cinfo, unsigned char** buf, unsigned long* len)
{
    //memory_dest_ptr dest;
    my_mem_dest_ptr dest;

    if (cinfo->dest == NULL) {  // first time for this JPEG object? 
        cinfo->dest = (struct jpeg_destination_mgr*)
                (*cinfo->mem->alloc_small)((j_common_ptr)cinfo, JPOOL_PERMANENT, sizeof(my_mem_destination_mgr));
    }

    dest = (my_mem_dest_ptr)cinfo->dest;
    dest->pub.init_destination = mem_init_destination;
    dest->pub.empty_output_buffer = mem_empty_output_buffer;
    dest->pub.term_destination = mem_term_destination;
    dest->pub.next_output_byte = *buf;
    dest->pub.free_in_buffer   = *len;
    dest->pub.next_output_byte = dest->buffer  = *buf;
    dest->pub.free_in_buffer   = dest->bufsize = *len;
    dest->outbuffer = buf;
    dest->outsize   = len;
    dest->newbuffer = NULL;
}


#endif  // JPEG_LIB_VERSION
#endif  // DISABLE_JPEG


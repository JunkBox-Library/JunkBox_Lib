/**
@brief    OpenJPEG 1.5 を使った JPEG 2000 画像の読み込みと，BSGraph への変換 (C 言語用)

ENABLE_OPENJPEG が定義されている場合だけ有効になる．OpenJPEG 2.x 用は jp2k_tool2 にある．

@file
@version  0.9
@date     2014/10/19
@author   Fumi.Iseki (C)

@attention
this software is based on OpenJPEG. http://www.openjpeg.org/
this software does not support OpenJpeg-1.3
*/

#include <limits.h>
#include "jp2k_tool.h"
#include "jbxl_state.h"

// C++ (g++) でコンパイルする場合 (C++Lib/GraphLib)．tools.h の freeNull() は C の場合だけ定義される
#ifdef CPLUSPLUS
    #ifndef freeNull
        #define freeNull(p)  {if((p)!=NULL) free(p); (p)=NULL;}
    #endif
#endif


#ifdef  ENABLE_OPENJPEG

#if OPENJPEG_VER <= JP2K_VER_15

void  init_jp2k(JP2KImage* jp)
{
    if (jp==NULL) return;
    //
    jp->xs    = 0;
    jp->ys    = 0;
    jp->col   = 0;
    jp->cmode = GRAPH_COLOR_RGBA;
    jp->state = JBXL_NORMAL;
    jp->image = NULL;
}


void  free_jp2k(JP2KImage* jp)
{
    if (jp==NULL) return;
    //
    if (jp->image!=NULL) {
        opj_image_destroy(jp->image);
    }
    init_jp2k(jp);
}


void  setup_jp2k(JP2KImage* jp)
{
    if (jp==NULL || jp->image==NULL || jp->image->comps==NULL) return;
    //
    jp->xs = jp->image->x1 - jp->image->x0;
    jp->ys = jp->image->y1 - jp->image->y0;

    int fac = (int)jp->image->comps->factor;
    jp->ws = (jp->xs + (1<<fac) - 1)>>fac;
    jp->hs = (jp->ys + (1<<fac) - 1)>>fac;

    jp->col = (int)jp->image->numcomps;
    /*
    if (jp->image->color_space==OPJ_CLRSPC_SRGB) {          /// 1
        jp->col = 3;
    }
    else if (jp->image->color_space==OPJ_CLRSPC_GRAY) {     /// 2
        jp->col = 1;
    }
    else if (jp->image->color_space==OPJ_CLRSPC_SYCC || jp->image->color_space==OPJ_CLRSPC_EYCC) {  /// 3, 4
        jp->col = 3;
    }
    else if (jp->image->color_space==OPJ_CLRSPC_CMYK) {     /// 5
        jp->col = 4;
    }
    */

    // 設定されないものについては，未対応
    jp->cmode = GRAPH_COLOR_UNKNOWN;
    int depth = (int)jp->image->comps->bpp;
    DEBUG_MODE PRINT_MESG("JBXL::JPEG2KIMage::setup_image: INFO: xs  = %d, ys = %d, col = %d, depth = %d\n", jp->xs, jp->ys, jp->col, depth);
    if (depth==0 || depth==8) {
        if      (jp->col==1) jp->cmode = GRAPH_COLOR_GRAY;
        else if (jp->col==3) jp->cmode = GRAPH_COLOR_RGB;
        else if (jp->col==4) jp->cmode = GRAPH_COLOR_RGBA;
    }
    if (jp->cmode==GRAPH_COLOR_UNKNOWN) {
        PRINT_MESG("JBXL::JPEG2KIMage::setup_image: unknown color mode: col = %d, depth = %d\n", jp->col, depth);
        jp->cmode = GRAPH_COLOR_RGBA;
    }

#if OPENJPEG_VER > JP2K_VER_12
    freeNull(jp->image->icc_profile_buf);
    jp->image->icc_profile_len = 0;
#endif
}


/**
JPEG 2000のヘッダからファイルの種類を返す．@n
ただし，ヘッダから JP2K_FMT_JPTであることは判別できないので，注意する．

@param buf ヘッダ情報の入った変数．最低12Byte必要．
@return    ファイル種別 (JP2K_FMT_NONE, JP2K_FMT_JP2, JP2K_FMT_J2K)
*/
int  get_jp2k_format(uByte* buf)
{
    int format = JP2K_FMT_NONE;

    if (!memcmp(buf, JP2K_MAGIC_RFC3745_JP2, 12) || !memcmp(buf, JP2K_MAGIC_JP2, 4)) {
        format = JP2K_FMT_JP2;
    }
    else if (!memcmp(buf, JP2K_MAGIC_J2K, 4)) {
        format = JP2K_FMT_J2K;
    }
    return format;
}


JP2KImage  read_jp2k_file(const char* fname)
{
    unsigned char head[12];
    JP2KImage jp;
    size_t rs;
    UNUSED(rs);

    init_jp2k(&jp);
    //
    if (fname==NULL) {
        jp.state = JBXL_GRAPH_IVDARG_ERROR;
        return jp;
    }

    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) {
        jp.state = JBXL_GRAPH_OPFILE_ERROR;
        return jp;
    }

    unsigned long size = file_size(fname);
    if (size<sizeof(head) || size>INT_MAX) {
        fclose(fp);
        jp.state = JBXL_GRAPH_HEADER_ERROR;
        return jp;
    }
    int len = (int)size;

    unsigned char* data = (unsigned char*)malloc(len);
    if (data==NULL) {
        fclose(fp);
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }
    memset(data, 0, len);

    if (fread(head, 1, sizeof(head), fp)!=sizeof(head) || fseek(fp, 0, SEEK_SET)!=0) {
        fclose(fp);
        free(data);
        jp.state = JBXL_GRAPH_HEADER_ERROR;
        return jp;
    }
    int format = get_jp2k_format(head);
    if (format==JP2K_FMT_NONE) format = JP2K_FMT_JPT;

    rs = fread(data, 1, (size_t)len, fp);
    fclose(fp);
    if (rs!=(size_t)len) {
        free(data);
        jp.state = JBXL_GRAPH_HEADER_ERROR;
        return jp;
    }

    jp = read_jp2k_data(data, len, format);
    free(data);

    return jp;
}


JP2KImage  read_jp2k_data(unsigned char* data, int len, int format)
{
    JP2KImage jp;
    init_jp2k(&jp);

    opj_dinfo_t* codec  = NULL;
    opj_cio_t*   stream = NULL;

    opj_dparameters_t parameters;   
    opj_set_default_decoder_parameters(&parameters);

    if (format==JP2K_FMT_J2K) {         // JPEG 2000 codestream
        codec = opj_create_decompress(CODEC_J2K);
    }   
    else if (format==JP2K_FMT_JP2) {    // JPEG 2000 compressed image data
        codec = opj_create_decompress(CODEC_JP2);
    }
    else if (format==JP2K_FMT_JPT) {    // JPEG 2000 JPIP
        codec = opj_create_decompress(CODEC_JPT);
    }
    else {
        PRINT_MESG("ERROR: JBXL::readJPEG2KData: unknown file format!\n");
        jp.state = JBXL_GRAPH_NODATA_ERROR;
        return jp;
    }

    if (codec==NULL) {
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }
    if (data==NULL || len<=0) {
        opj_destroy_decompress(codec);
        jp.state = JBXL_GRAPH_IVDARG_ERROR;
        return jp;
    }
    opj_setup_decoder(codec, &parameters);
    stream = opj_cio_open((opj_common_ptr)codec, data, len);
    if (stream==NULL) {
        opj_destroy_decompress(codec);
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }
    jp.image = opj_decode(codec, stream);
    if (jp.image==NULL) {
        opj_cio_close(stream);
        opj_destroy_decompress(codec);
        jp.state = JBXL_GRAPH_IVDDATA_ERROR;
        return jp;
    }

    setup_jp2k(&jp);

    opj_cio_close(stream);
    opj_destroy_decompress(codec);

    return jp;
}


/**
BSGraph  jp2k_toBSGraph(JP2KImage jp)

JPEG2000 の画像データを BSGraph (成分ごとのスライス) に変換する．

出力の大きさは縮小後の画像の大きさ (ws x hs)，スライス数は成分数．
成分ごとの大きさ (サブサンプリングされた成分を含む) は comps[k].w, h に従って拡大して参照する．
符号付きの成分は 0 起点に直し，8bit を超える精度の成分は上位 8bit に縮める．

@param  jp  JPEG2000 の画像データ．
@return 変換されたグラフィックデータ．
@retval JBXL_GRAPH_NODATA_ERROR @b stateメンバ: 画像データが無い．
@retval JBXL_GRAPH_IVDDATA_ERROR @b stateメンバ: 成分の大きさや精度が不正．
*/
BSGraph  jp2k_toBSGraph(JP2KImage jp)
{
    BSGraph vp;
    int i, j, k;

    memset(&vp, 0, sizeof(BSGraph));
    if (jp.image==NULL || jp.image->comps==NULL) {
        vp.state = JBXL_GRAPH_NODATA_ERROR;
        return vp;
    }
    if (jp.ws<=0 || jp.hs<=0 || jp.col<=0 || (unsigned int)jp.col>jp.image->numcomps) {
        vp.state = JBXL_GRAPH_IVDDATA_ERROR;
        return vp;
    }
    for (k=0; k<jp.col; k++) {
        opj_image_comp_t* comp = &jp.image->comps[k];
        // OpenJPEG 1.x では符号付き，2.x では符号無しの型なので long long で比較する．
        long long cw = (long long)comp->w, ch = (long long)comp->h, prec = (long long)comp->prec;
        if (comp->data==NULL || cw<=0 || ch<=0 || cw>INT_MAX/ch || prec<=0 || prec>31) {
            vp.state = JBXL_GRAPH_IVDDATA_ERROR;
            return vp;
        }
    }

    vp = make_BSGraph(jp.ws, jp.hs, jp.col);
    if (vp.gp==NULL) return vp;

    for (k=0; k<jp.col; k++) {
        opj_image_comp_t* comp = &jp.image->comps[k];
        int cw = (int)comp->w;
        int ch = (int)comp->h;
        int prec = (int)comp->prec;
        size_t zp = (size_t)k*jp.ws*jp.hs;
        for (j=0; j<jp.hs; j++) {
            int cj = (int)Min((long long)j*ch/jp.hs, ch-1);
            size_t yz = zp + (size_t)j*jp.ws;
            for (i=0; i<jp.ws; i++) {
                int ci = (int)Min((long long)i*cw/jp.ws, cw-1);
                long long value = comp->data[(size_t)cj*cw + ci];
                if (comp->sgnd) value += 1LL<<(prec-1);
                if (prec>8) value >>= prec - 8;
                vp.gp[yz + i] = (uByte)Max(0LL, Min(value, 255LL));
            }
        }
    }
    return vp;
}


#endif    // OPENJPEG_VER <= JP2K_VER_15
#endif    // ENABLE_OPENJPEG


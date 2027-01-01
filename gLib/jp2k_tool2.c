/**
@brief    OpenJPEG 2.x を使った JPEG 2000 画像の読み込みと，BSGraph への変換 (C 言語用)

ENABLE_OPENJPEG が定義されている場合だけ有効になる．OpenJPEG 1.5 用は jp2k_tool にある．

@file
@version  1.0
@date     2023/12/20
@author   Fumi.Iseki (C)

@attention
this software is based on OpenJPEG. http://www.openjpeg.org/
*/

#include "jp2k_tool.h"
#include "jbxl_state.h"


#ifdef  ENABLE_OPENJPEG

#if OPENJPEG_VER >= JP2K_VER_20

/**
JP2KImage を初期化する．既に持っているデータは解放しない．

@param[out] jp  初期化するデータ．持っている画像は解放しない．NULL なら何もしない
*/
void  init_jp2k(JP2KImage* jp)
{
    if (jp==NULL) return;
    //
    jp->xs    = 0;
    jp->ys    = 0;
    jp->ws    = 0;
    jp->hs    = 0;
    jp->col   = 0;
    jp->cmode = GRAPH_COLOR_RGBA;
    jp->state = JBXL_NORMAL;
    jp->image = NULL;
}


/**
JP2KImage の画像データを解放し，初期化する．jp 自体は解放しない．

@param[in,out] jp  解放するデータ．解放後は初期状態になる．NULL なら何もしない
*/
void  free_jp2k(JP2KImage* jp)
{
    if (jp==NULL) return;
    //
    if (jp->image!=NULL) {
        opj_image_destroy(jp->image);
    }
    init_jp2k(jp);
}


/**
読み込んだ画像（jp->image）から，JP2KImage の大きさとチャンネル数（xs, ys, ws, hs, col）を設定する．

画像の大きさ，成分数，色の種類を，image の内容から設定する．成分が 8bit でない場合，cmode は GRAPH_COLOR_UNKNOWN になる．
@param[in,out] jp  対象のデータ．image が無い場合は何もしない
*/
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
    int depth = (int)jp->image->comps->prec;    // bpp は OpenJPEG 2.x では使われない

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


/**
JP2KImage  read_jp2k_file(const char* fname)

JPEG 2000 のファイルを読み込む．形式（JP2，J2K，JPT）はファイルの先頭から判定し，どちらでもない場合は JPT とみなす．

@param  fname  ファイル名
@return 画像データ．要 free_jp2k()．失敗した場合は state に負数が入る（JBXL_GRAPH_IVDARG_ERROR, JBXL_GRAPH_OPFILE_ERROR,
        JBXL_GRAPH_HEADER_ERROR，または read_jp2k_data() のエラー）．
*/
JP2KImage  read_jp2k_file(const char* fname)
{
    unsigned char head[12];
    JP2KImage jp;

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

    if (fread(head, 1, sizeof(head), fp)!=sizeof(head) || fseek(fp, 0, SEEK_SET)!=0) {
        fclose(fp);
        jp.state = JBXL_GRAPH_HEADER_ERROR;
        return jp;
    }
    int format = get_jp2k_format(head);
    if (format==JP2K_FMT_NONE) format = JP2K_FMT_JPT;

#if OPENJPEG_VER < JP2K_VER_21
    jp = read_jp2k_data(fp, format);
    fclose(fp);
#else
    fclose(fp);
    jp = read_jp2k_data(fname, format);
#endif

    return jp;
}


/**
JPEG 2000 の画像データを，形式を指定して読み込む．

OpenJPEG 2.1 以降ではファイル名 fname を，それより前の版では開いたファイル fp を渡す．

@param  fname   ファイル名
@param  format  ファイルの形式．JP2K_FMT_J2K，JP2K_FMT_JP2，JP2K_FMT_JPT
@return 画像データ．要 free_jp2k()．失敗した場合は state に負数が入る
*/
#if OPENJPEG_VER < JP2K_VER_21
JP2KImage  read_jp2k_data(FILE* fp, int format)
#else
JP2KImage  read_jp2k_data(const char* fname, int format)
#endif
{
    JP2KImage jp;
    init_jp2k(&jp);

    opj_stream_t* stream = NULL;
    opj_codec_t*  codec  = NULL;

    opj_dparameters_t parameters;   
    opj_set_default_decoder_parameters(&parameters);

#if OPENJPEG_VER < JP2K_VER_21
    stream = opj_stream_create_default_file_stream(fp, 1);      // 2.0.0
#else
    stream = opj_stream_create_default_file_stream(fname, 1);   // 2.1.0
#endif

    if (stream==NULL){
        jp.state = JBXL_GRAPH_RDFILE_ERROR;
        return jp;
    }

    if (format==JP2K_FMT_J2K) {         // JPEG 2000 codestream
        codec = opj_create_decompress(OPJ_CODEC_J2K);
    }   
    else if (format==JP2K_FMT_JP2) {    // JPEG 2000 compressed image data
        codec = opj_create_decompress(OPJ_CODEC_JP2);
    }
    else if (format==JP2K_FMT_JPT) {    // JPEG 2000 JPIP
        codec = opj_create_decompress(OPJ_CODEC_JPT);
    }
    else {
        PRINT_MESG("ERROR: JBXL::readJPEG2KData: unknown file format!\n");
        opj_stream_destroy(stream);
        jp.state = JBXL_GRAPH_IVDARG_ERROR;
        return jp;
    }
    if (codec==NULL) {
        opj_stream_destroy(stream);
        jp.state = JBXL_GRAPH_MEMORY_ERROR;
        return jp;
    }

    if (!opj_setup_decoder(codec, &parameters) ){
        opj_stream_destroy(stream);
        opj_destroy_codec(codec);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }

#if OPENJPEG_VER >= JP2K_VER_25
    // allow_partial (OpenJPEG 2.5 以降)
    if (!opj_decoder_set_strict_mode(codec, OPJ_FALSE)) {       // #define OPJ_FALSE 0
        opj_stream_destroy(stream);
        opj_destroy_codec(codec);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }
#endif

    /*
    if (!opj_codec_set_threads(codec, 1)) {
        opj_stream_destroy(stream);
        opj_destroy_codec(codec);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }*/

    if (!opj_read_header(stream, codec, &jp.image)){
        opj_stream_destroy(stream);
        opj_destroy_codec(codec);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }

    if (!opj_set_decode_area(codec, jp.image, 0, 0, 0, 0)){
        opj_stream_destroy(stream);
        opj_destroy_codec(codec);
        free_jp2k(&jp);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }

    if (!(opj_decode(codec, stream, jp.image) && opj_end_decompress(codec, stream))) {
        opj_destroy_codec(codec);
        opj_stream_destroy(stream);
        free_jp2k(&jp);
        jp.state = JBXL_GRAPH_ERROR;
        return jp;
    }

    setup_jp2k(&jp);

    opj_stream_destroy(stream);
    opj_destroy_codec(codec);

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


#endif      // OPENJPEG_VER >= JP2K_VER_20
#endif      // ENABLE_OPENJPEG


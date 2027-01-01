/**
@brief    SUN Raster，CT (Moon)，DICOM，共通形式，ユーザ指定形式の画像ファイルの読み書き (C 言語用)
@file
@version  3.2
@date     2027/01/01
@author   Fumi.Iseki (C)

読み込んだデータは，CmnHead または濃淡画像の WSGraph に格納する．DICOM は読み込みだけに対応する．
*/

#include <stdint.h>

#include "gio.h"
#include "jbxl_state.h"


IRBound  ExRBound;


static int write_cmn_entry(FILE* fp, const CmnHead* hd)
{
    const uint32_t fields[] = {
        (uint32_t)hd->kind, (uint32_t)hd->xsize, (uint32_t)hd->ysize,
        (uint32_t)hd->zsize, (uint32_t)hd->depth, hd->bsize, hd->lsize, (uint32_t)hd->option
    };
    unsigned char wire[CMN_HEADER_WIRE_SIZE];
    for (size_t i=0; i<sizeof(fields)/sizeof(fields[0]); i++) {
        for (int j=0; j<4; j++) wire[i*4+j] = (unsigned char)(fields[i]>>(24-j*8));
    }
    return fwrite(wire, 1, sizeof(wire), fp)==sizeof(wire);
}


static int read_cmn_entry(FILE* fp, CmnHead* hd)
{
    unsigned char wire[CMN_HEADER_WIRE_SIZE];
    if (fread(wire, 1, sizeof(wire), fp)!=sizeof(wire)) return FALSE;
    uint32_t fields[8] = {0};
    for (size_t i=0; i<sizeof(fields)/sizeof(fields[0]); i++) {
        for (int j=0; j<4; j++) fields[i] = (fields[i]<<8)|wire[i*4+j];
    }
    hd->kind = (int32_t)fields[0];
    hd->xsize = (int32_t)fields[1];
    hd->ysize = (int32_t)fields[2];
    hd->zsize = (int32_t)fields[3];
    hd->depth = (int32_t)fields[4];
    hd->bsize = fields[5];
    hd->lsize = fields[6];
    hd->option = (int32_t)fields[7];
    return TRUE;
}


/// Select the on-disk layout by total length, independently of the host ABI.
static int seek_cmn_payload(FILE* fp, CmnHead* hd, int infer_data)
{
    if (fseek(fp, 0, SEEK_END)!=0) return FALSE;
    long length = ftell(fp);
    uint64_t expected = (uint64_t)CMN_HEADER_WIRE_SIZE+hd->bsize+hd->lsize;
    if (length<0 || (uint64_t)length<expected) return FALSE;
    uint64_t extra = (uint64_t)length-expected;
    int header = CMN_HEADER_WIRE_SIZE;
    if (extra==4 || extra==16) header += (int)extra;
    else if (extra!=0) {
        if (!infer_data || hd->lsize!=0 || extra>UINT32_MAX) return FALSE;
        hd->lsize = (uint32_t)extra;
    }
    return fseek(fp, header, SEEK_SET)==0;
}


static int read_cmn_block(FILE* fp, uByte** block, unsigned int size)
{
    if (size==0) return 0;
    *block = (uByte*)malloc(size);
    if (*block==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    if (fread(*block, 1, size, fp)!=size) return JBXL_GRAPH_HEADER_ERROR;
    return 0;
}


/// 画素数 xs*ys*zs が int に収まり，sWord の配列として確保できるサイズかを確認する．
static int cmn_pixel_count(int xs, int ys, int zs, int* count)
{
    if (xs<=0 || ys<=0 || zs<=0 || xs>INT_MAX/ys || xs*ys>INT_MAX/zs) return FALSE;
    if ((size_t)(xs*ys*zs)>SIZE_MAX/sizeof(sWord)) return FALSE;
    *count = xs*ys*zs;
    return TRUE;
}


/// 1画素 (depth+7)/8 バイトの画素データから index 番目の画素値を取り出す．
/// depth==16 はホストのバイト順（読み込み関数が変換済み），
/// それ以外の複数バイト画素はファイル上のビッグエンディアンのままとみなす．
static int64_t cmn_pixel_value(const uByte* data, size_t index, int depth)
{
    if (depth==16) {
        sWord value;
        memcpy(&value, data+index*2, sizeof(value));
        return value;
    }
    int bytes = (depth+7)/8;
    const uByte* ptr = data + index*bytes;
    uint64_t value = 0;
    for (int i=0; i<bytes; i++) value = (value<<8)|ptr[i];
    return (int64_t)value;
}


/// 読み込んだ共通ヘッダ hd を WSGraph に変換する．hd の領域は成否に関わらず解放する．
/// 画像寸法・画素深度から計算したデータ長が lsize 以下であることを確認する．
/// rb!=NULL なら境界データを返す（HAS_RBOUND が無ければ画像全体）．
static WSGraph cmn_to_wsgraph(CmnHead* hd, IRBound* rb)
{
    WSGraph gr;
    int  count;

    memset(&gr, 0, sizeof(WSGraph));

    int xs = hd->xsize;
    int ys = hd->ysize;
    int zs = Max(hd->zsize, 1);
    CmnHead size = *hd;
    size.zsize = zs;
    unsigned int need = cmn_image_data_size(&size);
    if (hd->depth<=0 || hd->depth>32 || !cmn_pixel_count(xs, ys, zs, &count) ||
        need==0 || hd->grptr==NULL || hd->lsize<need) {
        free_CmnHead(hd);
        gr.state = JBXL_GRAPH_HEADER_ERROR;
        return gr;
    }

    if (hd->depth==16) {
        gr.gp = (sWord*)hd->grptr;
        hd->grptr = NULL;
    }
    else {
        gr.gp = (sWord*)malloc((size_t)count*sizeof(sWord));
        if (gr.gp==NULL) {
            free_CmnHead(hd);
            gr.state = JBXL_GRAPH_MEMORY_ERROR;
            return gr;
        }
        // SUN RASTER の 24/32bit (BGR/XBGR) は 3色の平均で濃淡に変換する．
        int color = (hd->kind&0x00ff)==RAS_DATA && (hd->depth==24 || hd->depth==32);
        for (int i=0; i<count; i++) {
            if (color) {
                const uByte* px = hd->grptr + (size_t)i*(hd->depth/8) + (hd->depth==32);
                gr.gp[i] = (sWord)((px[0] + px[1] + px[2])/3);
            }
            else {
                int64_t value = cmn_pixel_value(hd->grptr, i, hd->depth);
                if (hd->depth>16) value >>= hd->depth - 15;     // 上位 15bit
                gr.gp[i] = (sWord)value;
            }
        }
    }

    gr.xs = xs;
    gr.ys = ys;
    gr.zs = zs;
    gr.state = JBXL_NORMAL;

    if (rb!=NULL) {
        rb->xmin = rb->ymin = rb->zmin = 0;
        rb->xmax = xs - 1;
        rb->ymax = ys - 1;
        rb->zmax = zs - 1;
    }

    if (hd->buf!=NULL && hd->bsize>=sizeof(CTHead) && checkBit(hd->kind, CT_DATA)) {
        CTHead chd;
        memcpy(&chd, hd->buf, sizeof(CTHead));
        if (rb!=NULL && checkBit(hd->kind, HAS_RBOUND)) {
            rb->xmin = chd.cutleft;
            rb->xmax = chd.cutright;
            rb->ymin = chd.cutup;
            rb->ymax = chd.cutdown;
            rb->zmin = chd.ctmin;
            rb->zmax = chd.ctmax;
        }
        if (chd.anydata[1]!=0 && (chd.anydata[1]==RZXY_RATE || checkBit(hd->kind, HAS_RZXY))) {
            double rzm = (double)chd.anydata[0]/chd.anydata[1];
            if (rzm<1.0 && rzm>0.1) set_RZxy(rzm);
        }
        if (chd.anydata[2]!=0 && checkBit(hd->kind, HAS_BASE)) {
            ZeroBase = chd.anydata[2];
        }
    }
    free_CmnHead(hd);
    return gr;
}


///////////////////////////////////////////////////////////////////////////////
// ファイル名によるI/Oサポート

/**
int  write_wsg_file(const char* fname, WSGraph gr)

グラフィックデータgrを CTファイルとして書き出す．
<ul>
<li>gr.zs<=1 なら CT_DATAとして保存される．</li>
<li>gr.zs >1 なら CT_3DM として保存される．</li>
<li>RZxy!=1.0 ならヘッダにその情報が埋め込まれる．</li>
</ul>

@param  *fname             保存する際のファイル名．
@param  gr                 保存するグラフィックデータ．

@retval 0                  正常終了．
@retval JBXL_GRAPH_IVDARG_ERROR fnameが NULL，または画像サイズが不正
@retval JBXL_GRAPH_NODATA_ERROR gr.gpが NULL
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
@retval JBXL_FILE_WRITE_ERROR   書き込みエラー
*/
int  write_wsg_file(const char* fname, WSGraph gr)
{
    CmnHead hd;

    if (fname==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (gr.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;

    init_CmnHead(&hd);
    hd.xsize = gr.xs;
    hd.ysize = gr.ys;
    hd.zsize = Max(gr.zs, 1);
    hd.depth = 16;
    hd.grptr = (uByte*)gr.gp;
    hd.kind  = hd.zsize>1 ? CT_3DM : CT_DATA;
    hd.lsize = cmn_image_data_size(&hd);
    if (hd.lsize==0) return JBXL_GRAPH_IVDARG_ERROR;

    hd.bsize = sizeof(CTHead);
    hd.buf   = (uByte*)calloc(1, hd.bsize);
    if (hd.buf==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    int ret = write_ct_file(fname, &hd);
    free(hd.buf);
    return ret;
}


/**
int  write_ras_file(const char* fname, WSGraph gr)

グラフィックデータ grを SUN RASTER形式でファイルに書き出す．モノクロ, 256階調．

2D 画像のみ．画素値は最大値(255以上)で 256階調に正規化される．

@param  fname  保存する際のファイル名．
@param  gr     保存するグラフィックデータ．

@retval 0      正常終了．
@retval JBXL_GRAPH_HEADER_ERROR 3D データ (gr.zs>1)
@retval JBXL_GRAPH_IVDARG_ERROR fnameが NULL，または画像サイズが不正
@retval JBXL_GRAPH_NODATA_ERROR gr.gpが NULL
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
@retval JBXL_FILE_WRITE_ERROR   書き込みエラー
*/
int  write_ras_file(const char* fname, WSGraph gr)
{
    CmnHead hd;

    if (fname==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (gr.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (gr.zs>1) return JBXL_GRAPH_HEADER_ERROR;      // 3D SunRaster is not supported

    init_CmnHead(&hd);
    hd.xsize = gr.xs;
    hd.ysize = gr.ys;
    hd.zsize = 1;
    hd.depth = 16;
    hd.kind  = CT_DATA;
    hd.grptr = (uByte*)gr.gp;
    hd.lsize = cmn_image_data_size(&hd);
    if (hd.lsize==0) return JBXL_GRAPH_IVDARG_ERROR;

    return write_ras_file_obit(fname, &hd, 8);
}


/**
int  write_file_rb(const char* fname, WSGraph gr, IRBound rb)

グラフィックデータgrを 境界データ付き CTファイルとして書き出す．
<ul>
<li>境界データは共通ヘッダの種別 (HAS_RBOUND) で識別するため，gr.zs<=1 でも CT_3DM として保存される．</li>
<li>境界データは CTヘッダの sWord 領域に保存されるため，-32768〜32767 の範囲で保存される．</li>
<li>RZxy!=1.0 ならヘッダにその情報が埋め込まれる．</li>
</ul>

@param  *fname  保存する際のファイル名．
@param  gr      保存するグラフィックデータ．
@param  rb      保存する境界データ．

@retval 0       正常終了．
@retval JBXL_GRAPH_IVDARG_ERROR fnameが NULL，または画像サイズが不正
@retval JBXL_GRAPH_NODATA_ERROR gr.gpが NULL
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
@retval JBXL_FILE_WRITE_ERROR   書き込みエラー
*/
int  write_file_rb(const char* fname, WSGraph gr, IRBound rb)
{
    CmnHead hd;
    CTHead* chd;

    if (fname==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (gr.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;

    init_CmnHead(&hd);
    hd.xsize = gr.xs;
    hd.ysize = gr.ys;
    hd.zsize = Max(gr.zs, 1);
    hd.depth = 16;
    hd.grptr = (uByte*)gr.gp;
    // 境界データは共通ヘッダの種別でしか識別できないため，2D でも CT_3DM で保存する．
    hd.kind  = CT_3DM | HAS_RBOUND;
    hd.lsize = cmn_image_data_size(&hd);
    if (hd.lsize==0) return JBXL_GRAPH_IVDARG_ERROR;

    hd.bsize = sizeof(CTHead);
    hd.buf   = (uByte*)calloc(1, hd.bsize);
    if (hd.buf==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    chd = (CTHead*)hd.buf;
    chd->cutleft  = rb.xmin;
    chd->cutright = rb.xmax;
    chd->cutup    = rb.ymin;
    chd->cutdown  = rb.ymax;
    chd->ctmin    = rb.zmin;
    chd->ctmax    = rb.zmax;

    // RZxy, ZeroBase は write_ct_file() が埋め込む．
    int ret = write_ct_file(fname, &hd);
    free(hd.buf);
    return ret;
}


/**
WSGraph  read_wsg_file(const char* fname)

グラフィックファイルを読み込む．

サポートしているデータ形式は read_xxx_file() と同じ (@b COMMON, @b CT_DATA, @b CT_3DM, @b RAS_DATA)．@n
境界データ付き (HAS_RBOUND) の場合は，境界データが ExRBound に入る．

画像寸法と画素深度 (1〜32bit) から計算したデータ長がデータ部の長さ以下であることを確認する．
画素は次のように sWord に変換される．
<ul>
<li>8bit以下: 1画素 1バイトの値．</li>
<li>9〜16bit: 16bit はそのまま．9〜15bit は 2バイトのビッグエンディアン値．</li>
<li>17bit以上: 1画素 (depth+7)/8 バイトのビッグエンディアン値の上位 15bit．
  ただし SUN RASTER の 24/32bit は BGR 3色の平均値．</li>
</ul>

@param  fname  読み込むを行うファイル名．

@return 読み込んだグラフィックデータ．
@retval NULL @b gpメンバ: エラー
        JBXL_GRAPH_OPFILE_ERROR @b stateメンバ: ファイルオープンエラー
        JBXL_GRAPH_MEMORY_ERROR @b stateメンバ: メモリエラー
        JBXL_GRAPH_HEADER_ERROR @b stateメンバ: ヘッダまたはデータ長が不正
        その他の負数 @b stateメンバ: read_xxx_file() のエラー
*/
WSGraph  read_wsg_file(const char* fname)
{
    WSGraph  gr;
    CmnHead  hd;

    hd = read_xxx_file(fname);
    if (hd.kind==HEADER_NONE) {
        memset(&gr, 0, sizeof(WSGraph));
        gr.state = hd.xsize<0 ? hd.xsize : JBXL_GRAPH_HEADER_ERROR;
        free_CmnHead(&hd);
        return gr;
    }

    // 境界データ付きの場合，境界データは ExRBound に入る．
    if (checkBit(hd.kind, HAS_RBOUND)) return cmn_to_wsgraph(&hd, &ExRBound);
    return cmn_to_wsgraph(&hd, NULL);
}


/**
WSGraph  read_ras_file(const char* fn)

SUN RASTER型グラフィックファイルを読み込む．

8, 16, 24, 32bit に対応する．画素の変換は read_wsg_file() と同じ
（24/32bit は BGR 3色の平均値）．

@param  fn  読み込むを行う SUN RASTERのファイル名．

@return 読み込んだグラフィックデータ．
@retval NULL @b gpメンバ: エラー
        JBXL_GRAPH_OPFILE_ERROR @b stateメンバ: ファイルオープンエラー
        JBXL_GRAPH_MEMORY_ERROR @b stateメンバ: メモリエラー
        JBXL_GRAPH_HEADER_ERROR @b stateメンバ: ファイル種別を認識できない．
*/
WSGraph  read_ras_file(const char* fn)
{
    FILE *fp;
    CmnHead hd;
    WSGraph gd;

    memset(&gd, 0, sizeof(WSGraph));

    if (fn==NULL || (fp=fopen(fn,"rb"))==NULL) {
        gd.state = JBXL_GRAPH_OPFILE_ERROR;
        return gd;
    }

    hd = read_ras_data(fp); 
    fclose(fp);
    if (hd.kind==HEADER_NONE) {
        gd.state = hd.xsize<0 ? hd.xsize : JBXL_GRAPH_HEADER_ERROR;
        free_CmnHead(&hd);
        return gd;
    }
    return cmn_to_wsgraph(&hd, NULL);
}


/**
WSGraph  read_wsg_file_rb(const char* fname, IRBound* rb)

境界データ付きとして,グラフィックファイルを読み込む．

サポートしているデータ形式と画素の変換は read_wsg_file() と同じ．@n
境界データを持たないファイルでは，rb に画像全体の範囲が入る．

@param  fname  読み込むを行うファイル名．
@param  rb     設定しない．境界データが入る．NULL なら境界データは返さない．

@return 読み込んだグラフィックデータ．
@retval NULL @b gpメンバ: エラー
        JBXL_GRAPH_OPFILE_ERROR @b stateメンバ: ファイルオープンエラー
        JBXL_GRAPH_MEMORY_ERROR @b stateメンバ: メモリエラー
        JBXL_GRAPH_HEADER_ERROR @b stateメンバ: ヘッダまたはデータ長が不正
        その他の負数 @b stateメンバ: read_xxx_file() のエラー
*/
WSGraph  read_wsg_file_rb(const char* fname, IRBound* rb)
{
    WSGraph  gr;
    CmnHead  hd;
    IRBound  dummy;

    if (rb==NULL) rb = &dummy;

    hd = read_xxx_file(fname);
    if (hd.kind==HEADER_NONE) {
        memset(&gr, 0, sizeof(WSGraph));
        gr.state = hd.xsize<0 ? hd.xsize : JBXL_GRAPH_HEADER_ERROR;
        free_CmnHead(&hd);
        return gr;
    }
    return cmn_to_wsgraph(&hd, rb);
}



///////////////////////////////////////////////////////////////////////////////
// ファイル名と共通ヘッダによるI/Oサポート

/**
int  write_ras_file_obit(const char* fn, CmnHead* hd, int obit)

色々な画像データをSUN RASTER型式でファイルに保存する．2D (先頭の 1スライス) のみ．

<ul>
<li>16bit の CT等のデータ (kind が RAS_DATA 以外) は obit で指定したビット数に変換する．
  obit==8 なら最大値 (255以上) で 256階調に正規化し，それ以外なら 24bit で保存する．</li>
<li>それ以外は 8, 16, 24, 32bit のデータをそのまま保存する (obitは無視)．
  16bit 画素はホストのバイト順とみなし，ネットワークバイト順で保存する．</li>
<li>ラスタ型は通常 RT_STANDARD (24/32bit は BGR の並び)．kind が RAS_DATA で hd->buf に SUN RASTER のヘッダ
  (read_ras_data() が設定する) がある場合はその型を確認し，24/32bit の RT_FORMAT_RGB はそのまま保存する．
  RT_BYTE_ENCODED などの未対応の型は JBXL_GRAPH_IVDARG_ERROR とする．</li>
<li>データ部は 1画素 depth/8 バイトの詰めた形式で，hd->lsize は xsize*ysize 画素分以上でなければならない．</li>
<li>1行は 16bit 境界に揃えられる．カラーマップは保存しない．hd は変更しない．</li>
</ul>

@param  fn    保存するファイル名．
@param  hd    保存するデータを既述した共通ヘッダ．
@param  obit  SUN RASTERの 1ピクセルのビット数(8, 24をサポート)．

@retval 0     正常終了．
@retval JBXL_GRAPH_IVDARG_ERROR fn, hdが NULL，画像サイズ，画素深度，データ長またはラスタ型が不正
@retval JBXL_GRAPH_NODATA_ERROR hd->grptrが NULL
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
@retval JBXL_FILE_WRITE_ERROR   書き込みエラー
*/
int  write_ras_file_obit(const char* fn, CmnHead* hd, int obit)
{
    FILE*   fp;
    RasHead shd;
    uByte*  ptr;
    int  i, depth, count;

    if (fn==NULL || hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (hd->grptr==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (!cmn_pixel_count(hd->xsize, hd->ysize, 1, &count)) return JBXL_GRAPH_IVDARG_ERROR;

    obit = (obit==8 || obit==-8) ? 8 : 24;       // INT_MIN の符号は変えられないので，絶対値は使わない
    int convert = hd->depth==16 && (hd->kind&0x00ff)!=RAS_DATA;     // CT -> RAS
    if (convert) depth = obit==8 ? 8 : 24;
    else {
        depth = hd->depth;
        if (depth!=8 && depth!=16 && depth!=24 && depth!=32) return JBXL_GRAPH_IVDARG_ERROR;
    }
    CmnHead size = *hd;     // 元データ (先頭のスライス) の大きさ
    size.zsize = 1;
    if (hd->lsize<cmn_image_data_size(&size)) return JBXL_GRAPH_IVDARG_ERROR;

    // ラスタ型 (画素の並び) は元のヘッダから引き継ぐ．
    int ras_type = RT_STANDARD;
    if (!convert && (hd->kind&0x00ff)==RAS_DATA && hd->buf!=NULL && hd->bsize>=sizeof(RasHead)) {
        RasHead org;
        memcpy(&org, hd->buf, sizeof(RasHead));
        if (org.ras_type!=RT_OLD && org.ras_type!=RT_STANDARD && org.ras_type!=RT_FORMAT_RGB) {
            return JBXL_GRAPH_IVDARG_ERROR;
        }
        if (org.ras_type==RT_FORMAT_RGB && (depth==24 || depth==32)) ras_type = RT_FORMAT_RGB;
    }

    // 1行は 16bit 境界に揃える．
    int bytes = depth/8;
    if (hd->xsize>(INT_MAX-1)/bytes) return JBXL_GRAPH_IVDARG_ERROR;
    int databyte = hd->xsize*bytes;
    int linebyte = databyte + databyte%2;
    if (linebyte>INT_MAX/hd->ysize) return JBXL_GRAPH_IVDARG_ERROR;
    int lsize = linebyte*hd->ysize;

    ptr = (uByte*)calloc(1, lsize);
    if (ptr==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    if (convert) {
        const uByte* src = hd->grptr;
        uWord max = 255;    // 8bit mode での最大値
        if (obit==8) {
            for (i=0; i<count; i++) {
                uWord value = (uWord)cmn_pixel_value(src, i, 16);
                max = Max(max, value);
            }
        }
        for (i=0; i<count; i++) {
            uWord value = (uWord)cmn_pixel_value(src, i, 16);
            uByte* dst = ptr + (size_t)(i/hd->xsize)*linebyte + (size_t)(i%hd->xsize)*bytes;
            if (obit==8) {
                dst[0] = (uByte)(255*(int)value/max);
            }
            else {
                dst[0] = (uByte)(value&0xff);
                dst[1] = (uByte)(value>>8);
                dst[2] = 0x00;
            }
        }
    }
    else {
        for (i=0; i<hd->ysize; i++) {
            uByte* dst = ptr + (size_t)i*linebyte;
            memcpy(dst, hd->grptr + (size_t)i*databyte, databyte);
            if (depth==16) hton_ar((sWord*)dst, databyte);
        }
    }

    memset(&shd, 0, sizeof(shd));
    shd.ras_magic    = RAS_MAGIC;
    shd.ras_width    = hd->xsize;
    shd.ras_height   = hd->ysize;
    shd.ras_depth    = depth;
    shd.ras_length   = lsize;
    shd.ras_type     = ras_type;
    shd.ras_maptype  = RMT_NONE;
    shd.ras_maplength= 0;
    hton_st(&shd, 4);

    if ((fp=fopen(fn,"wb"))==NULL) {
        free(ptr);
        return JBXL_GRAPH_OPFILE_ERROR;
    }
    int result = 0;
    if (fwrite(&shd, sizeof(RasHead), 1, fp)!=1 || fwrite(ptr, 1, lsize, fp)!=(size_t)lsize) {
        result = JBXL_FILE_WRITE_ERROR;
    }
    if (fclose(fp)!=0) result = JBXL_FILE_WRITE_ERROR;
    free(ptr);
    return result;
}


/**
int  write_ct_file(const char* fn, CmnHead* hd)

共通画像データをファイルに保存する．

元の共通画像データのヘッダ種別が CT_DATA または UN_KNOWNの場合は CT(MOON)形式で保存する．@n
CT_3DM 場合はそのまま共通形式(ヘッダ種別 CT_3DM)で保存する．

ヘッダに必要な情報:
@code
    UN_KNOWN -> CT(Moon)   need  hd->xsize, ysize, depth, lsize, grptr
    CT_DATA  -> CT(Moon)   need  hd->kind, xsize, ysize, depth, lsize, grptr, (buf, bsize)
    CT_3DM   -> CT_3DM     need  hd->kind, xsize, ysize, zsize, depth, lsize, grptr, (buf, bsize)
    ( )は省略可.
@endcode

<ul>
<li>CT(Moon)形式は 2D のみ (zsize<=1)．xsize, ysize は 32767 以下．
  CTヘッダの xsize, ysize には切り取り (cutleft など) 前の大きさを書き込む．</li>
<li>データ部は 1画素 (depth+7)/8 バイト (depth は 1〜32) で，hd->lsize はその大きさ以上でなければならない．
  16bit 画素はホストのバイト順とみなす．8bit以下は 1バイトの値，それ以外は
  ビッグエンディアン値とみなし，16bit を超える場合は上位 16bit を保存する．</li>
<li>buf は CT_DATA, CT_3DM の場合のみ，先頭の sizeof(CTHead) バイトまで使用する (ホストのバイト順)．</li>
<li>RZxy, ZeroBase が設定されていれば CTヘッダに埋め込む．</li>
<li>hd は変更しない．</li>
</ul>

@param  fn  保存するファイル名．
@param  hd  保存するデータを既述した共通ヘッダ．

@retval 0   正常終了．
@retval JBXL_GRAPH_IVDARG_ERROR fn, hdが NULL，画像サイズ，画素深度またはデータ長が不正
@retval JBXL_GRAPH_NODATA_ERROR hd->grptrが NULL
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
@retval JBXL_FILE_WRITE_ERROR   書き込みエラー
*/
int  write_ct_file(const char* fn, CmnHead* hd)
{
    CTHead  chd;
    CmnHead out;
    FILE*   fp;
    sWord*  wp;
    int  i, count;

    if (fn==NULL || hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (hd->grptr==NULL) return JBXL_GRAPH_NODATA_ERROR;

    int ct  = checkBit(hd->kind, CT_DATA) || checkBit(hd->kind, CT_3DM);
    int cmn = checkBit(hd->kind, CT_3DM);   // 共通ヘッダ付きで保存する
    int zs  = Max(hd->zsize, 1);
    if (!cmn && zs!=1) return JBXL_GRAPH_IVDARG_ERROR;          // CT(Moon) 形式は 2D のみ
    if (hd->depth<=0 || hd->depth>32 || !cmn_pixel_count(hd->xsize, hd->ysize, zs, &count) ||
        count>INT_MAX/(int)sizeof(sWord)) return JBXL_GRAPH_IVDARG_ERROR;

    CmnHead size = *hd;
    size.zsize = zs;
    if (hd->lsize<cmn_image_data_size(&size)) return JBXL_GRAPH_IVDARG_ERROR;

    // CTヘッダ（ホストのバイト順で作り，最後に変換する）
    memset(&chd, 0, sizeof(chd));
    if (ct && hd->buf!=NULL && hd->bsize>0) {
        memcpy(&chd, hd->buf, Min(hd->bsize, (unsigned int)sizeof(chd)));
    }
    if (cmn) {
        chd.xsize = (sWord)Min(hd->xsize, SWORDMAX);
        chd.ysize = (sWord)Min(hd->ysize, SWORDMAX);
    }
    else {
        // CT(Moon) 形式の xsize, ysize は切り取り前の大きさ．
        if (chd.cutleft<0 || chd.cutright<0 || chd.cutup<0 || chd.cutdown<0) return JBXL_GRAPH_IVDARG_ERROR;
        int xsize = hd->xsize + chd.cutleft + chd.cutright;
        int ysize = hd->ysize + chd.cutup + chd.cutdown;
        if (hd->xsize>SWORDMAX || hd->ysize>SWORDMAX || xsize>SWORDMAX || ysize>SWORDMAX) return JBXL_GRAPH_IVDARG_ERROR;
        chd.xsize = (sWord)xsize;
        chd.ysize = (sWord)ysize;
    }

    int kind = hd->kind;
    if (RZxy!=1.0 && RZxy>0.0 && RZxy*RZXY_RATE<=SWORDMAX && chk_RZxy()) {
        chd.anydata[0] = (sWord)(RZxy*RZXY_RATE);
        chd.anydata[1] = (sWord)RZXY_RATE;
        kind |= HAS_RZXY;
    }
    if (ZeroBase!=0) {
        chd.anydata[2] = (sWord)ZeroBase;
        kind |= HAS_BASE;
    }

    // 画素データを 16bit に変換する
    int lsize = count*(int)sizeof(sWord);
    wp = (sWord*)malloc(lsize);
    if (wp==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    for (i=0; i<count; i++) {
        int64_t value = cmn_pixel_value(hd->grptr, i, hd->depth);
        if (hd->depth>16) value >>= hd->depth - 16;     // 上位 16bit
        wp[i] = (sWord)value;
    }
    hton_st(&chd, 2);
    hton_ar(wp, lsize);

    if ((fp=fopen(fn,"wb"))==NULL) {
        free(wp);
        return JBXL_GRAPH_OPFILE_ERROR;
    }

    int result = 0;
    if (cmn) {
        out = *hd;
        out.kind  = kind;
        out.zsize = zs;
        out.depth = 16;
        out.bsize = sizeof(CTHead);
        out.lsize = (unsigned int)lsize;
        if (!write_cmn_entry(fp, &out)) result = JBXL_FILE_WRITE_ERROR;
    }
    if (result==0 && (fwrite(&chd, sizeof(chd), 1, fp)!=1 ||
                      fwrite(wp, 1, lsize, fp)!=(size_t)lsize)) result = JBXL_FILE_WRITE_ERROR;
    if (fclose(fp)!=0) result = JBXL_FILE_WRITE_ERROR;
    free(wp);
    return result;
}


/**
int  write_cmn_file(const char* fn, CmnHead* hd)

共通ヘッダとそのデータ部をそのまま書き込む．

@param  fn  書き込みを行うファイル名．
@param  hd  データを記述した共通ヘッダ．

@retval 0   正常終了．
@retval JBXL_GRAPH_OPFILE_ERROR ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー
*/
int  write_cmn_file(const char* fn, CmnHead* hd)
{
    if (fn==NULL || hd==NULL || (hd->bsize>0 && hd->buf==NULL) ||
        (hd->lsize>0 && hd->grptr==NULL)) return JBXL_GRAPH_IVDARG_ERROR;
    FILE* fp = fopen(fn, "wb");
    if (fp==NULL) return JBXL_GRAPH_OPFILE_ERROR;

    int written = write_cmn_entry(fp, hd) &&
        (hd->bsize==0 || fwrite(hd->buf, 1, hd->bsize, fp)==hd->bsize) &&
        (hd->lsize==0 || fwrite(hd->grptr, 1, hd->lsize, fp)==hd->lsize);
    int closed = fclose(fp);
    return written && closed==0 ? 0 : JBXL_FILE_WRITE_ERROR;
}


/**
CmnHead  read_xxx_file(const char* fn)

拡張read関数．色々なグラフィックファイルを読み込む．

サポートしているデータ形式は, 
@b COMMON, @b CT_DATA, @b CT_3DM, @b RAS_DATA．
ユーザ指定形式のヘッダなしデータは read_user_data() を使う．

@param  fn  読み込むを行うファイル名．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval HEADER_NONE @b kindメンバ: ヘッダ種別無し
@retval JBXL_GRAPH_OPFILE_ERROR @b xsizeメンバ: ファイルオープンエラー．
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
@retval JBXL_GRAPH_HEADER_ERROR @b xsizeメンバ: ヘッダエラー．
*/
CmnHead  read_xxx_file(const char* fn)
{
    CmnHead hd;
    init_CmnHead(&hd);
    FILE* fp = fn==NULL ? NULL : fopen(fn, "rb");
    if (fp==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }

    if (read_cmn_entry(fp, &hd) && hd.kind>=0 && hd.kind<=NUM_KDATA &&
        seek_cmn_payload(fp, &hd, FALSE)) {
        int result = read_cmn_block(fp, &hd.buf, hd.bsize);
        if (result==0) result = read_cmn_block(fp, &hd.grptr, hd.lsize);
        if (result==0) {
            if (is_little_endian()) cmn_swap_16bit_words(hd.buf, hd.bsize);
            cmn_convert_16bit_pixels(&hd, FALSE);
        }
        if (result<0) {
            free_CmnHead(&hd);
            hd.xsize = result;
        }
        else hd.zsize = Max(hd.zsize, 1);
        fclose(fp);
        return hd;
    }

    if (hd.kind==RAS_MAGIC) {
        hd = read_ras_data(fp); 
        fclose(fp);
        return hd;
    }
    
    hd = read_ct_data(fp);
    if (hd.kind!=HEADER_NONE && (uint64_t)file_size(fn)!=(uint64_t)hd.bsize+hd.lsize) {
        free_CmnHead(&hd);
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
    }

    fclose(fp);
    return hd;
}


/// read_cmn_header()，read_cmn_file() の共通処理．load_pixels が真なら画像データも読み込む．失敗した場合は xsize に負のエラー番号が入る．
static CmnHead read_cmn(const char* fn, int load_pixels)
{
    CmnHead hd;
    init_CmnHead(&hd);
    FILE* fp = fn==NULL ? NULL : fopen(fn, "rb");
    if (fp==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }
    int result = JBXL_GRAPH_HEADER_ERROR;
    if (read_cmn_entry(fp, &hd) && seek_cmn_payload(fp, &hd, TRUE)) {
        result = read_cmn_block(fp, &hd.buf, hd.bsize);
        if (result==0 && load_pixels) result = read_cmn_block(fp, &hd.grptr, hd.lsize);
    }
    fclose(fp);
    if (result<0) {
        free_CmnHead(&hd);
        hd.xsize = result;
    }
    return hd;
}


/**
CmnHead  read_cmn_header(const char* fn)

共通ヘッダの読み込み．データ部の読み込みは行わない．

@param  fn  読み込みを行うファイル名．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval HEADER_NONE @b kindメンバ: ヘッダ種別無し
@retval JBXL_GRAPH_OPFILE_ERROR @b xsizeメンバ: ファイルオープンエラー．
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
*/
CmnHead  read_cmn_header(const char* fn)
{
    return read_cmn(fn, FALSE);
}


/**
CmnHead  read_cmn_file(const char* fn)

共通ヘッダを持ったファイルの読み込み．

@param  fn  読み込みを行うファイル名．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval HEADER_NONE @b kindメンバ: ヘッダ種別無し
@retval JBXL_GRAPH_OPFILE_ERROR @b xsizeメンバ: ファイルオープンエラー．
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
*/
CmnHead  read_cmn_file(const char* fn)
{
    return read_cmn(fn, TRUE);
}



///////////////////////////////////////////////////////////////////////////////
// ファイル識別子と共通ヘッダによるI/Oサポート

/**
CmnHead  read_user_data(FILE* fp, CmnHead* chd)

オペレータ指定のヘッダ形式にしたがってグラフィックファイルを読み込む．

正の画像寸法と画素深度から計算したデータ長が lsize と一致することを確認する．
16ビット画素はホストのバイト順に変換する．

@param  fp   読み込むファイルのファイル識別子．
@param  chd  USERSET_DATA の形式，画像寸法，画素深度，ヘッダ長とデータ長を指定する．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval JBXL_GRAPH_HEADER_ERROR @b xsizeメンバ: ヘッダまたは画像寸法が不正．
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
@retval JBXL_FILE_READ_ERROR @b xsizeメンバ: ヘッダまたは画素データの読み込みに失敗．
*/
CmnHead  read_user_data(FILE* fp, CmnHead* chd)
{
    CmnHead hd;
    init_CmnHead(&hd);

    if (fp==NULL || chd==NULL || (chd->kind&0x00ff)!=USERSET_DATA ||
        chd->lsize==0 || chd->lsize!=cmn_image_data_size(chd)) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }

    int result = JBXL_FILE_READ_ERROR;
    if (fseek(fp, 0, SEEK_END)==0) {
        long length = ftell(fp);
        if (length>=0 && (uint64_t)length>=(uint64_t)chd->bsize+chd->lsize &&
            fseek(fp, 0, SEEK_SET)==0) {
            hd.entry = chd->entry;
            result = read_cmn_block(fp, &hd.buf, hd.bsize);
            if (result==0) result = read_cmn_block(fp, &hd.grptr, hd.lsize);
            if (result==JBXL_GRAPH_HEADER_ERROR) result = JBXL_FILE_READ_ERROR;
        }
    }
    if (result!=0) {
        free_CmnHead(&hd);
        hd.xsize = result;
        return hd;
    }

    cmn_convert_16bit_pixels(&hd, checkBit(hd.kind, HAS_LENDIAN)!=0);
    return hd;
}


/**
CmnHead  read_ras_data(FILE* fp)

SUN RASTER形式のグラフィックファイルを読み込む．

8, 16, 24, 32bit で，ラスタ型が RT_OLD, RT_STANDARD, RT_FORMAT_RGB の形式に対応する．
RT_BYTE_ENCODED などの圧縮形式は読み込まない (JBXL_GRAPH_HEADER_ERROR)．@n
データ部は行末の詰め物を除いた 1画素 depth/8 バイトの形式になり，16bit 画素はホストのバイト順に変換される．
24/32bit の画素の並びはファイルのまま (RT_FORMAT_RGB なら RGB，それ以外は BGR) で，ラスタ型は hd.buf のヘッダに残る．
カラーマップは読み飛ばす．

@param  fp  読み込むを行うファイルのファイル識別子．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval HEADER_NONE @b kindメンバ: ヘッダ種別無し
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
@retval JBXL_GRAPH_HEADER_ERROR @b xsizeメンバ: 未対応の形式，またはデータが不正．
*/
CmnHead  read_ras_data(FILE* fp)
{
    RasHead raster;
    CmnHead hd;
    int  bytes, stride, row;        // goto より前で宣言する（C++ では初期化を飛び越える goto はエラー）
    long length;
    init_CmnHead(&hd);

    if (fp==NULL || fseek(fp, 0, SEEK_SET)!=0 ||
        fread(&raster, 1, sizeof(raster), fp)!=sizeof(raster)) goto invalid;
    ntoh_st(&raster, 4);

    // 1画素 1バイト以上の非圧縮形式のみ（1bit などのパック形式と RT_BYTE_ENCODED などは未対応）
    if (raster.ras_magic!=RAS_MAGIC || raster.ras_width<=0 || raster.ras_height<=0 ||
        (raster.ras_depth!=8 && raster.ras_depth!=16 && raster.ras_depth!=24 && raster.ras_depth!=32) ||
        (raster.ras_type!=RT_OLD && raster.ras_type!=RT_STANDARD && raster.ras_type!=RT_FORMAT_RGB) ||
        raster.ras_maplength<0) goto invalid;
    bytes = (raster.ras_depth+7)/8;
    if (raster.ras_type==RT_OLD && raster.ras_length==0) {
        // 古い形式では ras_length が 0 のことがある．行は 16bit 境界に揃っている．
        if (raster.ras_width>(INT_MAX-1)/bytes) goto invalid;
        int line = raster.ras_width*bytes;
        line += line%2;
        if (line>INT_MAX/raster.ras_height) goto invalid;
        raster.ras_length = line*raster.ras_height;
    }
    if (raster.ras_length<=0 || raster.ras_length%raster.ras_height!=0) goto invalid;
    stride = raster.ras_length/raster.ras_height;
    if (raster.ras_width>stride/bytes) goto invalid;
    row = raster.ras_width*bytes;

    if (fseek(fp, 0, SEEK_END)!=0) goto invalid;
    length = ftell(fp);
    if (length<(long)sizeof(raster) || raster.ras_maplength>length-(long)sizeof(raster) ||
        raster.ras_length>length-(long)sizeof(raster)-raster.ras_maplength ||
        fseek(fp, (long)sizeof(raster), SEEK_SET)!=0) goto invalid;

    hd.kind = RAS_DATA;
    hd.xsize = raster.ras_width;
    hd.ysize = raster.ras_height;
    hd.zsize = 1;
    hd.depth = raster.ras_depth;
    hd.bsize = sizeof(raster);
    hd.lsize = row*hd.ysize;
    hd.buf = (uByte*)malloc(hd.bsize);
    hd.grptr = (uByte*)malloc(hd.lsize);
    if (hd.buf==NULL || hd.grptr==NULL) {
        free_CmnHead(&hd);
        hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
        return hd;
    }
    memcpy(hd.buf, &raster, sizeof(raster));
    if (fseek(fp, raster.ras_maplength, SEEK_CUR)!=0) goto invalid;
    for (int y=0; y<hd.ysize; y++) {
        if (fread(hd.grptr+y*row, 1, row, fp)!=(size_t)row) goto invalid;
        int padding = stride-row;
        if (padding>0 && (fseek(fp, padding-1, SEEK_CUR)!=0 || fgetc(fp)==EOF)) goto invalid;
    }
    if (hd.depth==16) {
        sWord* pixels = (sWord*)hd.grptr;
        for (unsigned int i=0; i<hd.lsize/2; i++) pixels[i] = ntohs(pixels[i]);
    }
    return hd;

invalid:
    free_CmnHead(&hd);
    hd.xsize = JBXL_GRAPH_HEADER_ERROR;
    return hd;
}


/**
CmnHead  read_ct_data(FILE* fp)

CT_DATA形式のグラフィックファイルを読み込む．

@param  fp  読み込むを行うファイルのファイル識別子．

@return 読み込んだグラフィックデータの共通ヘッダ．
@retval HEADER_NONE @b kindメンバ: ヘッダ種別無し
@retval JBXL_GRAPH_MEMORY_ERROR @b xsizeメンバ: メモリエラー．
*/
CmnHead  read_ct_data(FILE* fp)
{
    CTHead chd;
    CmnHead hd;
    init_CmnHead(&hd);

    int result = JBXL_FILE_READ_ERROR;
    if (fp!=NULL && fseek(fp, 0, SEEK_END)==0) {
        long length = ftell(fp);
        if (length>=0 && fseek(fp, 0, SEEK_SET)==0 &&
            fread(&chd, 1, sizeof(chd), fp)==sizeof(chd)) {
            ntoh_st(&chd, 2);
            hd.xsize = chd.xsize - chd.cutleft - chd.cutright;
            hd.ysize = chd.ysize - chd.cutup - chd.cutdown;
            hd.zsize = 1;
            hd.depth = 16;
            hd.bsize = sizeof(chd);
            hd.lsize = cmn_image_data_size(&hd);

            if (hd.lsize==0) result = JBXL_GRAPH_HEADER_ERROR;
            else if ((uint64_t)length>=(uint64_t)hd.bsize+hd.lsize) {
                hd.buf = (uByte*)malloc(hd.bsize);
                if (hd.buf==NULL) result = JBXL_GRAPH_MEMORY_ERROR;
                else {
                    memcpy(hd.buf, &chd, hd.bsize);
                    result = read_cmn_block(fp, &hd.grptr, hd.lsize);
                    if (result==JBXL_GRAPH_HEADER_ERROR) result = JBXL_FILE_READ_ERROR;
                }
            }
        }
    }

    if (result!=0) {
        free_CmnHead(&hd);
        hd.xsize = result;
        return hd;
    }
    hd.kind = CT_DATA;
    cmn_convert_16bit_pixels(&hd, FALSE);
    return hd;
}



///////////////////////////////////////////////////////////////////////////////
// DICOM

/// DICOM はリトルエンディアン
static uWord  dicom_word(const uByte* ptr)
{
    return (uWord)(ptr[0] | (ptr[1]<<8));
}


static uDWord  dicom_dword(const uByte* ptr)
{
    return (uDWord)ptr[0] | ((uDWord)ptr[1]<<8) | ((uDWord)ptr[2]<<16) | ((uDWord)ptr[3]<<24);
}


/**
int  dicom_header(FILE* fp, int fsize, int* dsize, int* xsize, int* ysize, int* depth, double* rzxy)

DICOM型式のファイルからヘッダを読みだす．

@param       fp     DICOM型式ファイルへのファイル識別子
@param       fsize  ファイルのサイズ．
@param[out]  dsize  グラフィックデータの大きさが格納される．
@param[out]  xsize  Xサイズが格納される．
@param[out]  ysize  Yサイズが格納される．
@param[out]  depth  デプス(bit)が格納される．
@param[out]  rzxy   Z軸の歪が格納される．0.0 なら不明（値が無い，又は数値でない（有限でない，ロケールに依存しない変換ができない場合を含む））．

DICOM はリトルエンディアンとして解釈する (ホストのバイト順に依存しない)．
値の長さがヘッダの範囲を越える要素は無視する．

@retval 1以上       読みこんだヘッダの大きさ (Byte単位)．
@retval 0           ヘッダの区切りを識別できなかった．
@retval JBXL_GRAPH_IVDARG_ERROR  不正な引数 (fp, fsize, dsize)
@retval JBXL_GRAPH_MEMORY_ERROR  メモリ不足
@retval JBXL_FILE_READ_ERROR     読み込みエラー
*/
int  dicom_header(FILE* fp, int fsize, int* dsize, int* xsize, int* ysize, int* depth, double* rzxy)
{
    int    i, j, sz, ln;
    int    xs = 0, ys = 0, dp = 0;
    double rz = 0.0;
    uByte  dt[2], cn[4];
    uByte* wp;

    if (fp==NULL || fsize<=0 || dsize==NULL) return JBXL_GRAPH_IVDARG_ERROR;

    *dsize = 0;
    if (rzxy!=NULL) *rzxy = 0.0;
    if (fseek(fp, 0, SEEK_SET)!=0) return JBXL_FILE_READ_ERROR;

    /////////////////////////////////////////////////////////////////////
    // ヘッダの区切り（画素データ要素）を検出
    int64_t rp = 0;     // 読み込んだバイト数
    int found = FALSE;
    while (!found && fread(dt, sizeof(dt), 1, fp)==1) {
        rp += sizeof(dt);
        if (dicom_word(dt)!=DICOM_PIXEL_GROUP) continue;
        if (fread(dt, sizeof(dt), 1, fp)!=1) break;
        rp += sizeof(dt);
        if (dicom_word(dt)!=DICOM_PIXEL_ELEMENT) continue;
        if (fread(cn, sizeof(cn), 1, fp)!=1) break;
        rp += sizeof(cn);
        if (dicom_word(cn)==DICOM_PIXCEL_VR && dicom_word(cn+2)==0x0000) {
            if (fread(cn, sizeof(cn), 1, fp)!=1) break;
            rp += sizeof(cn);
        }
        uDWord len = dicom_dword(cn);
        if (len>0 && len<=(uDWord)INT_MAX && rp+(int64_t)len<=fsize) {      // footer
            *dsize = (int)len;
            found = TRUE;
        }
    }
    if (!found || rp>INT_MAX) return 0;

    sz = (int)rp;
    wp = (uByte*)malloc(sz);
    if (wp==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    /////////////////////////////////////////////////////////////////////
    // ヘッダ読み込み
    if (fseek(fp, 0, SEEK_SET)!=0 || fread(wp, 1, sz, fp)!=(size_t)sz) {
        free(wp);
        *dsize = 0;
        return JBXL_FILE_READ_ERROR;
    }

    int nw = sz/2;
    for (i=0; i+4<=nw; i++) {
        if (dicom_word(wp+2*i)!=DICOM_IMAGE_GROUP) continue;

        uWord  element = dicom_word(wp+2*(i+1));
        uWord  vr = dicom_word(wp+2*(i+2));
        int64_t len;
        if ((element==DICOM_PXLSPC_ELEMENT && vr==DICOM_STR_VR) ||
            (element!=DICOM_PXLSPC_ELEMENT && vr==DICOM_INT_VR)) len = dicom_word(wp+2*(i+3));
        else len = dicom_dword(wp+2*(i+2));
        int64_t off = 2*(int64_t)(i+4);
        if (len>sz-off) continue;               // 値がヘッダの外にはみ出す
        ln = (int)len;
        uByte* bp = wp + off;

        // Z方向の歪
        if (element==DICOM_PXLSPC_ELEMENT) {
            char   rx[LNAME], ry[LNAME];
            memset(rx, 0, LNAME);
            memset(ry, 0, LNAME);
            if (ln<LNAME-1) {
                j = 0;
                while (j<ln-1 && bp[j]!='\\') {
                    rx[j] = bp[j];
                    j++;
                }
                ln -= j + 1;
                bp += j + 1;
                j   = 0;
                while (j<ln-1 && bp[j]!=' ') {
                    ry[j] = bp[j];
                    j++;
                }
                if (!strcmp(rx, ry)) {
                    if (!str_to_double_finite(rx, &rz)) rz = 0.0;     // 数値でない場合は不明 (0.0)．NaN にしない
                } 
            }
        }
        else if (element==DICOM_XSIZE_ELEMENT || element==DICOM_YSIZE_ELEMENT || element==DICOM_DEPTH_ELEMENT) {
            int value = 0;
            if      (ln==2) value = (int)(sWord)dicom_word(bp);
            else if (ln==4) value = (int)dicom_dword(bp);
            else continue;
            if      (element==DICOM_XSIZE_ELEMENT) xs = value;      // X サイズ
            else if (element==DICOM_YSIZE_ELEMENT) ys = value;      // Y サイズ
            else                                   dp = value;      // Depth
        }
    }
    free(wp);
    
    if (rzxy!=NULL)  *rzxy  = rz;
    if (xsize!=NULL) *xsize = xs;
    if (ysize!=NULL) *ysize = ys;
    if (depth!=NULL) *depth = dp;
    
    return sz;
}


/**
WSGraph  read_dicom_file(const char* fn)

DICOM型式 (16bit画素, リトルエンディアン) のファイルを読み込む．
Z方向の歪が分かれば RZxy に設定する．

@param  fn  読み込むファイル名．

@return 読み込んだグラフィックデータ．
@retval NULL @b gpメンバ: エラー
        JBXL_GRAPH_IVDARG_ERROR @b stateメンバ: fn が NULL
        JBXL_GRAPH_NOFILE_ERROR @b stateメンバ: ファイルが無いか空
        JBXL_GRAPH_OPFILE_ERROR @b stateメンバ: ファイルオープンエラー
        JBXL_GRAPH_HEADER_ERROR @b stateメンバ: ヘッダが不正，または未対応の画素形式
        JBXL_GRAPH_MEMORY_ERROR @b stateメンバ: メモリエラー
        JBXL_FILE_READ_ERROR    @b stateメンバ: 読み込みエラー
*/
WSGraph  read_dicom_file(const char* fn)
{
    int  sz, dsize, xsize, ysize, depth;
    double rzxy;
    FILE*  fp;
    WSGraph vp;

    memset(&vp, 0, sizeof(WSGraph));
    if (fn==NULL) {
        vp.state = JBXL_GRAPH_IVDARG_ERROR;
        return vp;
    }

    unsigned long fsize = file_size(fn);
    if (fsize==0) {
        vp.state = JBXL_GRAPH_NOFILE_ERROR;
        return vp;
    }
    if (fsize>INT_MAX) {
        vp.state = JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    if ((fp=fopen(fn,"rb"))==NULL) {
        vp.state = JBXL_GRAPH_OPFILE_ERROR;
        return vp;
    }

    sz = dicom_header(fp, (int)fsize, &dsize, &xsize, &ysize, &depth, &rzxy);
    if (sz<=0) {
        fclose(fp);
        vp.state = sz<0 ? sz : JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    DEBUG_MODE PRINT_MESG("read_dicom_file: xsize = %d, ysize = %d, depth = %d, RZxy = %f\n", xsize, ysize, depth, rzxy);

    // 16bit 画素のみ対応
    if (xsize<=0 || ysize<=0 || (depth+7)/8!=2 || xsize>INT_MAX/ysize ||
        xsize*ysize>INT_MAX/2 || dsize!=xsize*ysize*2) {
        unset_RZxy();
        fclose(fp);
        vp.state = JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    vp = make_WSGraph(xsize, ysize, 1);
    if (vp.gp==NULL) {
        fclose(fp);
        return vp;
    }

    if (fseek(fp, sz, SEEK_SET)!=0 || fread(vp.gp, 1, dsize, fp)!=(size_t)dsize) {
        fclose(fp);
        free_WSGraph(&vp);
        vp.state = JBXL_FILE_READ_ERROR;
        return vp;
    }
    fclose(fp);
    if (!is_little_endian()) cmn_swap_16bit_words((uByte*)vp.gp, dsize);

    if (rzxy>0.0) set_RZxy(rzxy);   
    vp.state = JBXL_NORMAL;
    return vp;
}


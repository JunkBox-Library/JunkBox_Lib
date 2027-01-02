/**
@brief    SUN Raster，CT (Moon)，DICOM，JPEG，共通形式，ユーザ指定形式の画像ファイルの読み書き
@file     Gio.cpp
@author   Fumi.Iseki (C)

ファイルの種類を自動判別し，共通画像ヘッダ CmnHead に読み込む．DICOM は読み込みだけに対応する．
*/

#include "tools++.h"
#include "Gio.h"
#include "JpegTool.h"


using namespace jbxl;


///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ファイル識別子と共通ヘッダによるI/Oサポート

/**
CmnHead  jbxl::readRasData(FILE* fp)

SUN RASTER形式のグラフィックファイルを読み込む．

@param  fp  読み込むを行うファイルのファイル識別子．

8, 16, 24, 32bit の非圧縮形式 (RT_OLD, RT_STANDARD, RT_FORMAT_RGB) のみ読み込む．
行末の詰め物とカラーマップは読み飛ばす．16bit 画素はホストのバイト順にする．
24bit (BGR) と 32bit (XBGR) の画素は 1バイトの成分の並びなので，ファイルの並びのまま格納する（バイト順の変換は不要）．

@return 読み込んだグラフィックデータの共通ヘッダ．エラー場合 kindメンバは HEADER_NONEとなる．
@retval JBXL_GRAPH_HEADER_ERROR @b xsize 不正なヘッダ，または未対応の形式．
@retval JBXL_GRAPH_MEMORY_ERROR @b xsize メモリエラー．
@retval JBXL_FILE_READ_ERROR    @b xsize 読み込みエラー（ファイルが短い）．
*/
CmnHead  jbxl::readRasData(FILE* fp)
{
    RasHead raster;
    CmnHead hd;
    init_CmnHead(&hd);

    int result = JBXL_GRAPH_HEADER_ERROR;
    if (fp==NULL || fseek(fp, 0, SEEK_SET)!=0 || fread(&raster, sizeof(raster), 1, fp)!=1) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        return hd;
    }
    ntoh_st(&raster, 4);

    // 1画素 1バイト以上の非圧縮形式のみ（1bit などのパック形式と RT_BYTE_ENCODED などは未対応）
    if (raster.ras_magic!=RAS_MAGIC || raster.ras_width<=0 || raster.ras_height<=0 ||
        (raster.ras_depth!=8 && raster.ras_depth!=16 && raster.ras_depth!=24 && raster.ras_depth!=32) ||
        (raster.ras_type!=RT_OLD && raster.ras_type!=RT_STANDARD && raster.ras_type!=RT_FORMAT_RGB) ||
        raster.ras_maplength<0) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    int bytes = (raster.ras_depth+7)/8;
    if (raster.ras_type==RT_OLD && raster.ras_length==0) {
        // 古い形式では ras_length が 0 のことがある．行は 16bit 境界に揃っている．
        if (raster.ras_width>(INT_MAX-1)/bytes) {
            hd.xsize = JBXL_GRAPH_HEADER_ERROR;
            return hd;
        }
        int line = raster.ras_width*bytes;
        line += line%2;
        if (line>INT_MAX/raster.ras_height) {
            hd.xsize = JBXL_GRAPH_HEADER_ERROR;
            return hd;
        }
        raster.ras_length = line*raster.ras_height;
    }
    // 1行のバイト数 (stride) は，画素データ (row) 以上でなければならない．
    if (raster.ras_length<=0 || raster.ras_length%raster.ras_height!=0) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    int stride = raster.ras_length/raster.ras_height;
    if (raster.ras_width>stride/bytes) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    int row = raster.ras_width*bytes;

    // ファイルの長さを確認する
    long length = -1;
    if (fseek(fp, 0, SEEK_END)==0) length = ftell(fp);
    if (length<(long)sizeof(raster) || raster.ras_maplength>length-(long)sizeof(raster) ||
        raster.ras_length>length-(long)sizeof(raster)-raster.ras_maplength ||
        fseek(fp, (long)sizeof(raster)+raster.ras_maplength, SEEK_SET)!=0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        return hd;
    }

    hd.kind  = RAS_DATA;
    hd.xsize = raster.ras_width;
    hd.ysize = raster.ras_height;
    hd.zsize = 1;
    hd.depth = raster.ras_depth;
    hd.bsize = sizeof(raster);
    hd.lsize = row*hd.ysize;
    hd.buf   = (uByte*)malloc(hd.bsize);
    hd.grptr = (uByte*)malloc(hd.lsize);
    if (hd.buf==NULL || hd.grptr==NULL) {
        free_CmnHead(&hd);
        hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
        return hd;
    }
    memcpy(hd.buf, &raster, sizeof(raster));

    // 行末の詰め物は読み飛ばす
    result = 0;
    for (int y=0; y<hd.ysize && result==0; y++) {
        if (fread(hd.grptr+(size_t)y*row, 1, row, fp)!=(size_t)row) result = JBXL_FILE_READ_ERROR;
        else if (stride>row && fseek(fp, stride-row, SEEK_CUR)!=0) result = JBXL_FILE_READ_ERROR;
    }
    if (result!=0) {
        free_CmnHead(&hd);
        hd.xsize = result;
        return hd;
    }

    if (hd.depth==16) {
        sWord* wptr = (sWord*)hd.grptr;
        for (unsigned int i=0; i<hd.lsize/2; i++) wptr[i] = ntohs(wptr[i]);
    }

    return hd;
}


/**
int  jbxl::checkWriteRasData(const CmnHead* hd, int obit, int* depth, int* ras_type)

SUN RASTER 形式で保存するデータを検査して，出力の画素深度とラスタ型を決める．ファイルを作る前の検査用（内部用）．

@param       hd        保存するデータ．変更しない
@param       obit      writeRasData() の obit
@param[out]  depth     出力の画素深度．NULL なら返さない
@param[out]  ras_type  出力のラスタ型．NULL なら返さない
@return 0．エラーの場合は JBXL_GRAPH_NODATA_ERROR，JBXL_GRAPH_IVDARG_ERROR
*/
int  jbxl::checkWriteRasData(const CmnHead* hd, int obit, int* depth, int* ras_type)
{
    int  dummy_depth, dummy_type;
    if (depth==NULL)    depth    = &dummy_depth;
    if (ras_type==NULL) ras_type = &dummy_type;

    if (hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (hd->grptr==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (hd->xsize<=0 || hd->ysize<=0 || hd->xsize>INT_MAX/hd->ysize) return JBXL_GRAPH_IVDARG_ERROR;
    int count = hd->xsize*hd->ysize;

    bool convert = hd->depth==16 && (hd->kind&0x00ff)!=RAS_DATA;     // CT -> RAS
    if (convert) *depth = (obit==8 || obit==-8) ? 8 : 24;
    else {
        *depth = hd->depth;
        if (*depth!=8 && *depth!=16 && *depth!=24 && *depth!=32) return JBXL_GRAPH_IVDARG_ERROR;
    }
    // 元データ（先頭のスライス）が lsize に収まっていること
    int src_bytes = hd->depth/8;
    if (count>INT_MAX/src_bytes || hd->lsize<(unsigned int)(count*src_bytes)) return JBXL_GRAPH_IVDARG_ERROR;

    // ラスタ型 (画素の並び) は元のヘッダから引き継ぐ．
    *ras_type = RT_STANDARD;
    if (!convert && (hd->kind&0x00ff)==RAS_DATA && hd->buf!=NULL && hd->bsize>=sizeof(RasHead)) {
        RasHead org;
        memcpy(&org, hd->buf, sizeof(RasHead));
        if (org.ras_type!=RT_OLD && org.ras_type!=RT_STANDARD && org.ras_type!=RT_FORMAT_RGB) {
            return JBXL_GRAPH_IVDARG_ERROR;
        }
        if (org.ras_type==RT_FORMAT_RGB && (*depth==24 || *depth==32)) *ras_type = RT_FORMAT_RGB;
    }

    // 1行は 16bit 境界に揃える．
    int bytes = *depth/8;
    if (hd->xsize>(INT_MAX-1)/bytes) return JBXL_GRAPH_IVDARG_ERROR;
    int linebyte = hd->xsize*bytes;
    linebyte += linebyte%2;
    if (linebyte>(INT_MAX-(int)sizeof(RasHead))/hd->ysize) return JBXL_GRAPH_IVDARG_ERROR;

    return 0;
}


/**
int  jbxl::writeRasData(FILE* fp, CmnHead* hd, int obit)

色々な画像データをSUN RASTER型式でファイルに保存する．

@param  fp   保存するファイルポインタ．
@param  hd   保存するデータを既述した共通ヘッダ．
@param  obit SUN RASTERの 1ピクセルのビット数(8, 24をサポート)．

16bit の CT等のデータ (kind が RAS_DATA 以外) は obit で指定したビット数 (8 または 24) に変換する．
それ以外は 8, 16, 24, 32bit のデータをそのまま保存する．ヘッダは作り直し，1行は 16bit 境界に揃える．
hd->lsize は xsize*ysize 画素分以上でなければならない．hd は変更しない．

@retval >0    書き込んだバイト数．
@retval JBXL_GRAPH_IVDARG_ERROR   fp, hd が NULL，画像サイズ，画素深度，データ長またはラスタ型が不正．
@retval JBXL_GRAPH_NODATA_ERROR   hd->grptr が NULL．
@retval JBXL_GRAPH_MEMORY_ERROR   メモリエラー．
@retval JBXL_FILE_WRITE_ERROR     書き込みエラー．
*/
int  jbxl::writeRasData(FILE* fp, CmnHead* hd, int obit)
{
    RasHead shd;
    int  i, depth, ras_type;

    if (fp==NULL || hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    int chk = checkWriteRasData(hd, obit, &depth, &ras_type);
    if (chk<0) return chk;

    int  count   = hd->xsize*hd->ysize;
    bool convert = hd->depth==16 && (hd->kind&0x00ff)!=RAS_DATA;     // CT -> RAS
    obit = (obit==8 || obit==-8) ? 8 : 24;       // INT_MIN の符号は変えられないので，絶対値は使わない

    // 1行は 16bit 境界に揃える．
    int bytes    = depth/8;
    int databyte = hd->xsize*bytes;
    int linebyte = databyte + databyte%2;
    int lsize = linebyte*hd->ysize;

    uByte* ptr = (uByte*)malloc(lsize);
    if (ptr==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    memset(ptr, 0, lsize);

    if (convert) {
        uWord* wp  = (uWord*)hd->grptr;
        int    max = 255;   // 8bit mode での最大値
        if (obit==8) {
            for (i=0; i<count; i++) max = Max(max, (int)wp[i]);
        }
        for (i=0; i<count; i++) {
            uByte* dst = ptr + (size_t)(i/hd->xsize)*linebyte + (size_t)(i%hd->xsize)*bytes;
            if (obit==8) {
                dst[0] = (uByte)(255*(int)wp[i]/max);
            }
            else {      // ホストに依らず (下位, 上位, 0) の並び
                dst[0] = (uByte)(wp[i]&0xff);
                dst[1] = (uByte)(wp[i]>>8);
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

    // ヘッダは常に作り直す（カラーマップなし）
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

    int ret = (int)sizeof(RasHead) + lsize;
    if (fwrite(&shd, sizeof(RasHead), 1, fp)!=1 || fwrite(ptr, lsize, 1, fp)!=1) ret = JBXL_FILE_WRITE_ERROR;
    free(ptr);

    return ret;
}


/// 呼び出し側でファイル位置とデータ長を確認してから読み込む．
static int readImagePayload(FILE* fp, CmnHead& hd, bool cnt, bool common)
{
    if (hd.bsize>0) {
        hd.buf = (uByte*)malloc(hd.bsize);
        if (hd.buf==NULL) return JBXL_GRAPH_MEMORY_ERROR;
        if (fread(hd.buf, 1, hd.bsize, fp)!=hd.bsize) return JBXL_FILE_READ_ERROR;
        if (common && is_little_endian()) cmn_swap_16bit_words(hd.buf, hd.bsize);
    }
    if (hd.lsize==0) return 0;

    hd.grptr = (uByte*)malloc(hd.lsize);
    if (hd.grptr==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    // パディングなしの画像でスライスの境界が分かる場合だけ進捗を表示する．
    CVCounter* counter = NULL;
    if (cnt && hd.zsize>=10 && hd.lsize==cmn_image_data_size(&hd)) {
        counter = GetUsableGlobalCounter();
    }
    if (counter==NULL) {
        return fread(hd.grptr, 1, hd.lsize, fp)==hd.lsize ? 0 : JBXL_FILE_READ_ERROR;
    }

    size_t slice = hd.lsize/(unsigned int)hd.zsize;
    counter->SetMax(hd.zsize/10 + (hd.zsize%10!=0));
    counter->SetPos(0);
    for (int i=0; i<hd.zsize; i++) {
        if (fread(hd.grptr+(size_t)i*slice, 1, slice, fp)!=slice) return JBXL_FILE_READ_ERROR;
        if (i%10==9 || i==hd.zsize-1) {
            counter->StepIt();
            if (counter->isCanceled()) return JBXL_GRAPH_CANCEL;
        }
    }
    counter->PutFill();
    return 0;
}


/**
CmnHead  jbxl::readUserSetData(FILE* fp, CmnHead* chd, bool cnt=false)

オペレータ指定のヘッダ形式にしたがってグラフィックファイルを読み込む．
正の画像寸法と画素深度から計算したデータ長が lsize と一致することを確認する．
16ビット画素はホストのバイト順に変換する．

@param     fp   読み込むファイルのファイル識別子．
@param[in] chd  USERSET_DATA の形式，画像寸法，画素深度，ヘッダ長とデータ長を指定する．
@param     cnt  true で Z が10以上，かつ利用可能なカウンタがあれば進捗を表示する．

@return 読み込んだグラフィックデータの共通ヘッダ．エラー時は kind が HEADER_NONE になる．
@retval JBXL_GRAPH_HEADER_ERROR  @b xsize ヘッダまたは画像寸法が不正．
@retval JBXL_GRAPH_MEMORY_ERROR  @b xsize メモリエラー．
@retval JBXL_FILE_READ_ERROR     @b xsize ヘッダまたは画素データの読み込みに失敗．
@retval JBXL_GRAPH_CANCEL        @b xsize キャンセル．
*/
CmnHead  jbxl::readUserSetData(FILE* fp, CmnHead* chd, bool cnt)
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
            result = readImagePayload(fp, hd, cnt, false);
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


/// ファイル名を受け取る既存 API では，Z と lsize の省略を許す．
static int prepareUserSetHeader(CmnHead* hd, uint64_t file_size)
{
    if (hd->zsize==0) hd->zsize = 1;
    unsigned int size = cmn_image_data_size(hd);
    if (size==0 || (hd->lsize!=0 && hd->lsize!=size)) return JBXL_GRAPH_HEADER_ERROR;
    hd->lsize = size;

    uint64_t expected = (uint64_t)hd->bsize+size;
    if (file_size<expected) return JBXL_FILE_READ_ERROR;
    return file_size==expected ? 0 : JBXL_GRAPH_HEADER_ERROR;
}


/// 共通ヘッダの旧レイアウトも，実ファイル長と一致する場合に限り読み込む．
static int commonHeaderSize(const CmnHead& hd, uint64_t file_size)
{
    uint64_t size = (uint64_t)CMN_HEADER_WIRE_SIZE+hd.bsize+hd.lsize;
    if (file_size<size) return 0;
    uint64_t extra = file_size-size;
    if (extra!=0 && extra!=4 && extra!=16) return 0;
    return CMN_HEADER_WIRE_SIZE+(int)extra;
}


static void readCommonPayload(FILE* fp, CmnHead& hd, int header_size, bool cnt, bool little_endian)
{
    if (hd.zsize<=0) hd.zsize = 1;

    int result = JBXL_GRAPH_HEADER_ERROR;
    if (header_size!=0 && (hd.depth!=16 || hd.lsize%2==0)) {
        result = fseek(fp, header_size, SEEK_SET)==0
                 ? readImagePayload(fp, hd, cnt, true) : JBXL_FILE_READ_ERROR;
    }
    if (result!=0) {
        free_CmnHead(&hd);
        hd.xsize = result;
        return;
    }

    cmn_convert_16bit_pixels(&hd, little_endian);
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// CTファイルサポート
//

/**
CmnHead  jbxl::readMoonFile(const char* fn, bool no_ntoh)

MOON_DATA形式（16bit）のグラフィックファイルを読み込む．

@param  fn       読み込むを行うファイル名．
@param  no_ntoh  trueの場合，エンディアンの変換を行わない．

@return 読み込んだグラフィックデータの共通ヘッダ．@n
        エラー場合 kindメンバは HEADER_NONEとなる．またエラーの種類により xsizeが変化する．

@retval JBXL_GRAPH_MEMORY_ERROR @b xsize メモリエラー．
*/
CmnHead  jbxl::readMoonFile(const char* fn, bool no_ntoh)
{
    CmnHead hd;
    FILE* fp;
    unsigned int fsz;

    memset(&hd, 0, sizeof(CmnHead));
    hd.kind  = HEADER_NONE;

    fsz = file_size(fn);
    if (fsz==0) {
        hd.xsize = JBXL_GRAPH_NOFILE_ERROR;
        return hd;
    }
    if ((fp=fopen(fn,"rb"))==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }

    hd = readMoonData(fp, fsz, no_ntoh);
    fclose(fp);
    return hd;
}


/**
CmnHead  jbxl::readMoonData(FILE* fp, unsigned int fsz, bool no_ntoh)

MOON_DATA形式（16bit）のグラフィックファイルを読み込む．

@param  fp       読み込むを行うファイルのファイル識別子．
@param  fsz      ファイルのサイズ（チェックに使用, 0以下ならチェックしない）
@param  no_ntoh  @b trueの場合，エンディアンの変換を行わない．

@return 読み込んだグラフィックデータの共通ヘッダ． @n
        エラー場合 kindメンバは HEADER_NONEとなる．またエラーの種類により xsizeが変化する．
@retval -2 @b xsize メモリエラー．
*/
CmnHead  jbxl::readMoonData(FILE* fp, unsigned int fsz, bool no_ntoh)
{
    CTHead chd;
    CmnHead hd;
    init_CmnHead(&hd);

    if (fp==NULL || fseek(fp, 0, SEEK_END)!=0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        return hd;
    }
    long length = ftell(fp);
    if (length<0 || fseek(fp, 0, SEEK_SET)!=0 ||
        fread(&chd, 1, sizeof(chd), fp)!=sizeof(chd)) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        return hd;
    }

    ntoh_st(&chd, 2);
    hd.xsize = chd.xsize - chd.cutleft - chd.cutright;
    hd.ysize = chd.ysize - chd.cutup - chd.cutdown;
    hd.zsize = 1;
    hd.depth = 16;
    hd.bsize = sizeof(chd);
    hd.lsize = cmn_image_data_size(&hd);

    uint64_t expected = (uint64_t)hd.bsize+hd.lsize;
    if (hd.lsize==0 || (fsz>0 && fsz!=expected)) {
        init_CmnHead(&hd);
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }

    int result = JBXL_FILE_READ_ERROR;
    if ((uint64_t)length>=expected && fseek(fp, 0, SEEK_SET)==0) {
        result = readImagePayload(fp, hd, false, true);
    }
    if (result!=0) {
        free_CmnHead(&hd);
        hd.xsize = result;
        return hd;
    }

    hd.kind = MOON_DATA;
    if (!no_ntoh) cmn_convert_16bit_pixels(&hd, false);
    return hd;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// DICOM

/// DICOM はリトルエンディアン
static uWord  _dicom_word(const uByte* ptr)
{
    return (uWord)(ptr[0] | (ptr[1]<<8));
}


static uDWord  _dicom_dword(const uByte* ptr)
{
    return (uDWord)ptr[0] | ((uDWord)ptr[1]<<8) | ((uDWord)ptr[2]<<16) | ((uDWord)ptr[3]<<24);
}


/**
int  jbxl::dicomHeader(FILE* fp, int fsize, int* dsize, int* xsize, int* ysize, int* depth, double* rzxy)
 
DICOM型式のファイルからヘッダを読みだす．

@param      fp     DICOM型式ファイルへのファイル識別子
@param      fsize  ファイルのサイズ．
@param[out] dsize  グラフィックデータの大きさが格納される．
@param[out] xsize  グラフィックデータの Xサイズが格納される．
@param[out] ysize  グラフィックデータの Yサイズが格納される．
@param[out] depth  グラフィックデータのデプス(Bit)が格納される．
@param[out] rzxy   Z軸の歪．0.0 なら不明．

DICOM はリトルエンディアンとして解釈する (ホストのバイト順に依存しない)．
値の長さがヘッダの範囲を越える要素は無視する．

@retval >0  読みこんだヘッダの大きさ (Byte単位)．
@retval 0   ヘッダの区切りを識別できなかった．
@retval JBXL_GRAPH_IVDARG_ERROR  不正な引数 (fp, fsize, dsize)
@retval JBXL_GRAPH_MEMORY_ERROR  メモリ不足
@retval JBXL_FILE_READ_ERROR     読み込みエラー
*/
int  jbxl::dicomHeader(FILE* fp, int fsize, int* dsize, int* xsize, int* ysize, int* depth, double* rzxy)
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
    long long rp = 0;   // 読み込んだバイト数
    bool found = false;
    while (!found && fread(dt, sizeof(dt), 1, fp)==1) {
        rp += sizeof(dt);
        if (_dicom_word(dt)!=DICOM_PIXEL_GROUP) continue;
        if (fread(dt, sizeof(dt), 1, fp)!=1) break;
        rp += sizeof(dt);
        if (_dicom_word(dt)!=DICOM_PIXEL_ELEMENT) continue;
        if (fread(cn, sizeof(cn), 1, fp)!=1) break;
        rp += sizeof(cn);
        if (_dicom_word(cn)==DICOM_PIXCEL_VR && _dicom_word(cn+2)==0x0000) {
            if (fread(cn, sizeof(cn), 1, fp)!=1) break;
            rp += sizeof(cn);
        }
        uDWord len = _dicom_dword(cn);
        if (len>0 && len<=(uDWord)INT_MAX && rp+(long long)len<=fsize) {     // footer
            *dsize = (int)len;
            found = true;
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
        if (_dicom_word(wp+2*i)!=DICOM_IMAGE_GROUP) continue;

        uWord element = _dicom_word(wp+2*(i+1));
        uWord vr = _dicom_word(wp+2*(i+2));
        long long len;
        if ((element==DICOM_PXLSPC_ELEMENT && vr==DICOM_STR_VR) ||
            (element!=DICOM_PXLSPC_ELEMENT && vr==DICOM_INT_VR)) len = _dicom_word(wp+2*(i+3));
        else len = _dicom_dword(wp+2*(i+2));
        long long off = 2*(long long)(i+4);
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
                    double val = atof_c(rx);        // ロケールに依存しない．変換できない場合は NaN
                    if (val==val) rz = val;
                } 
            }
        }
        else if (element==DICOM_XSIZE_ELEMENT || element==DICOM_YSIZE_ELEMENT || element==DICOM_DEPTH_ELEMENT) {
            int value = 0;
            if      (ln==2) value = (int)(sWord)_dicom_word(bp);
            else if (ln==4) value = (int)_dicom_dword(bp);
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
MSGraph<sWord>   jbxl::readDicomFile(const char* fn)

DICOM形式のデータを読み込む．

@param  fn  ファイル名
@attention
現在はまだ限定的な機能しか持たない．画素が 16bit（9～16bit を 2バイトに格納したもの）のファイルだけに対応する．
それ以外のファイルはエラー（JBXL_GRAPH_HEADER_ERROR）になる．

@return 読み込んだデータ．エラーの場合は gp が NULL で，xs と state にエラーコードが入る．
*/
MSGraph<sWord>   jbxl::readDicomFile(const char* fn)
{
    MSGraph<sWord> vp;

    if (fn==NULL) {
        vp.xs = vp.state = JBXL_GRAPH_IVDARG_ERROR;
        return vp;
    }

    unsigned long fsize = file_size(fn);
    if (fsize==0 || fsize==(unsigned long)-1 || fsize==(unsigned long)-2) {
        vp.xs = vp.state = JBXL_GRAPH_NOFILE_ERROR;
        return vp;
    }
    if (fsize>INT_MAX) {
        vp.xs = vp.state = JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    FILE* fp = fopen(fn, "rb");
    if (fp==NULL) {
        vp.xs = vp.state = JBXL_GRAPH_OPFILE_ERROR;
        return vp;
    }

    vp = readDicomData(fp, (int)fsize);

    fclose(fp);
    return vp;
}


/**
MSGraph<sWord>   jbxl::readDicomData(FILE* fp, int fsize)

DICOM形式（16bit画素，リトルエンディアン）のデータを読み込む．画素はホストのバイト順になる．

@param  fp     DICOM のファイル．この関数では閉じない
@param  fsize  ファイルの大きさ（バイト）
@return 読み込んだデータ．エラーの場合は gp が NULL で，xs と state にエラーコードが入る．
*/
MSGraph<sWord>   jbxl::readDicomData(FILE* fp, int fsize)
{
    int   sz, dsize;
    int   xsize, ysize, depth;
    double rzxy;
    MSGraph<sWord> vp;

    sz = dicomHeader(fp, fsize, &dsize, &xsize, &ysize, &depth, &rzxy);
    if (sz<=0) {
        vp.xs = vp.state = sz<0 ? sz : JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    // 16bit 画素のみ対応
    if (xsize<=0 || ysize<=0 || (depth+7)/8!=2 || xsize>INT_MAX/ysize ||
        xsize*ysize>INT_MAX/2 || dsize!=xsize*ysize*2) {
        vp.xs = vp.state = JBXL_GRAPH_HEADER_ERROR;
        return vp;
    }

    vp.set(xsize, ysize, 1, 0, 0, rzxy);
    if (vp.gp==NULL) {
        vp.init();
        vp.xs = vp.state = JBXL_GRAPH_MEMORY_ERROR;
        return vp;
    }

    if (fseek(fp, sz, SEEK_SET)!=0 || fread(vp.gp, dsize, 1, fp)!=1) {
        vp.free();
        vp.xs = vp.state = JBXL_FILE_READ_ERROR;
        return vp;
    }
    if (!is_little_endian()) {
        for (int i=0; i<xsize*ysize; i++) vp.gp[i] = (sWord)_dicom_word((uByte*)&vp.gp[i]);
    }

    return vp;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ファイル名と共通ヘッダによるI/O統合

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// ファイル名と共通ヘッダ

/**
CmnHead  jbxl::readXHead(const char* fn, CmnHead* chd)

ファイルの Commonヘッダ情報を読み込む．データ本体は読み込まない．
ファイル種別の識別に使用する．

@param  fn       ヘッダの読み込みを行うファイル名．
@param[out] chd  ヘッダ情報を格納する．

@return 読み込んだグラフィックデータを記述する共通ヘッダ（データ本体は無し）．@n
        エラーなら kind=HEADER_ERROR となる．
*/
CmnHead  jbxl::readXHead(const char* fn, CmnHead* chd)
{
    FILE    *fp;
    int    fsz, csz;
    CmnHead hd;

    memset(&hd, 0, sizeof(CmnHead));
    hd.kind = HEADER_NONE;

    unsigned long length = file_size(fn);
    if (length==0 || length==(unsigned long)-1 || length==(unsigned long)-2) {
        hd.xsize = JBXL_GRAPH_NOFILE_ERROR;
        return hd;
    }
    if (length>INT_MAX) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    fsz = (int)length;

    ///////////////////////////////////////////////////////////////////////
    // オペレータ指定のデータ形式を確認（予めヘッダに情報が設定されている）
    //
    if (chd!=NULL && (chd->kind&0x00ff)==USERSET_DATA) {
        int result = prepareUserSetHeader(chd, length);
        if (result==0) hd.entry = chd->entry;
        else hd.xsize = result;
        return hd;
    }

    if ((fp=fopen(fn,"rb"))==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }

    ///////////////////////////////////////////////////////////////////////
    // 共通ヘッダの読み込み
    //

    int hsz = sizeof(CmnHead_Entry);
    fseek(fp, 0, 0);
    size_t ret = fread(&hd.entry, hsz, 1, fp);
    hd.buf   = NULL;
    hd.grptr = NULL;
    ntoh_st(&hd, 4);
    if (ret==0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        hd.kind  = HEADER_NONE;
        fclose(fp);
        return hd;
    }

    // Sun Raster
    if (hd.kind==RAS_MAGIC) {
        hd.kind = RAS_DATA;
        DEBUG_MODE PRINT_MESG("JBXL::readXHead: Sun Raster File\n");
        hd.depth = hd.zsize;
        hd.zsize = 1;
        hd.lsize = file_size(fn) - sizeof(RasHead);
        hd.bsize = 0;
        fclose(fp);
        return hd;
    }

    // Common ヘッダ
    hsz = commonHeaderSize(hd, length);
    if (hd.kind>0 && hd.kind<=NUM_KDATA && hsz!=0) {
        if (hd.zsize<=0) hd.zsize = 1;
        if (hd.bsize>0) {
            hd.buf = (uByte*)malloc(hd.bsize);
            if (hd.buf==NULL) {
                free_CmnHead(&hd);
                hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
                hd.kind  = HEADER_NONE;
                fclose(fp);
                return hd;
            }
            if (fseek(fp, hsz, SEEK_SET)!=0 || fread(hd.buf, 1, hd.bsize, fp)!=hd.bsize) {
                free_CmnHead(&hd);
                hd.xsize = JBXL_FILE_READ_ERROR;
                fclose(fp);
                return hd;
            }
            if (is_little_endian()) cmn_swap_16bit_words(hd.buf, hd.bsize);
        }

        DEBUG_MODE {
            PRINT_MESG("JBXL::readXHead: Common ヘッダ\n");
            PRINT_MESG("JBXL::readXHead: ヘッダ種別     kind  = %d\n", hd.kind);
            PRINT_MESG("JBXL::readXHead: ファイルサイズ fsz   = %d\n", fsz);
            PRINT_MESG("JBXL::readXHead: ヘッダサイズ   hsz   = %d\n", hsz);
            PRINT_MESG("JBXL::readXHead: ヘッダバッファ bsize = %d\n", hd.bsize);
            PRINT_MESG("JBXL::readXHead: データサイズ   lsize = %d\n", hd.lsize);
            PRINT_MESG("JBXL::readXHead: サイズ         %dx%dx%d %d\n", hd.xsize, hd.ysize, hd.zsize, hd.depth);
        }
        fclose(fp);
        return hd;
    }
    memset(&hd, 0, sizeof(CmnHead));

    ///////////////////////////////////////////////////////////////////////
    // CT File (Moon)
    //
    CTHead cthd;
    csz = sizeof(CTHead);
    fseek(fp, 0, 0);
    ret = fread(&cthd, csz, 1, fp);
    ntoh_st(&cthd, 2);
    if (ret==0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        hd.kind  = HEADER_NONE;
        fclose(fp);
        return hd;
    }
    hd.xsize = cthd.xsize - cthd.cutleft - cthd.cutright;
    hd.ysize = cthd.ysize - cthd.cutup   - cthd.cutdown;
    hd.zsize = 1;
    hd.depth = 16;
    hd.bsize = csz;
    hd.lsize = cmn_image_data_size(&hd);

    if (hd.lsize!=0 && length==(uint64_t)hd.bsize+hd.lsize) {
        hd.kind = MOON_DATA;
        hd.buf  = (uByte*)malloc(csz);
        if (hd.buf==NULL) {
            free_CmnHead(&hd);
            hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
            hd.kind  = HEADER_NONE;
            fclose(fp);
            return hd;
        }
        memcpy(hd.buf, &cthd, csz);

        DEBUG_MODE {
            PRINT_MESG("JBXL::readXHead: CT ファイル\n");
            PRINT_MESG("JBXL::readXHead: ヘッダ種別     kind  = %d\n", hd.kind);
            PRINT_MESG("JBXL::readXHead: ファイルサイズ fsz   = %d\n", fsz);
            PRINT_MESG("JBXL::readXHead: ヘッダサイズ   hsz   = %zu\n", sizeof(CmnHead_Entry));
            PRINT_MESG("JBXL::readXHead: ヘッダバッファ bsize = %d\n", hd.bsize);
            PRINT_MESG("JBXL::readXHead: データサイズ   lsize = %d\n", hd.lsize);
            PRINT_MESG("JBXL::readXHead: サイズ         %dx%dx%d %d\n", hd.xsize, hd.ysize, hd.zsize, hd.depth);
        }
        fclose(fp);
        return hd;
    }
    memset(&hd, 0, sizeof(CmnHead));

    ///////////////////////////////////////////////////////////////////////
    // Dicom
    //
    int   ls, sz, dsize, xsize, ysize, depth;
    double rzxy;

    sz = dicomHeader(fp, fsz, &dsize, &xsize, &ysize, &depth, &rzxy);
    ls = 0;
    if (sz>0 && xsize>0 && ysize>0 && depth>0 && depth<=32 &&
        (long long)xsize*ysize*((depth+7)/8)<=INT_MAX) ls = xsize*ysize*((depth+7)/8);
    if (sz>0 && ls>0 && dsize==ls) {
        hd.kind  = DICOM_DATA;
        hd.xsize = xsize;
        hd.ysize = ysize;
        hd.zsize = 1;
        hd.depth = depth;
        hd.bsize = sizeof(CTHead);
        hd.lsize = ls;
        hd.buf   = (uByte*)malloc(hd.bsize);
        hd.grptr = NULL; 
        if (hd.buf==NULL) {
            init_CmnHead(&hd);
            hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
            fclose(fp);
            return hd;
        }
                                 
        CTHead* pcthd = (CTHead*)hd.buf;
        memset(pcthd, 0, hd.bsize);
        pcthd->xsize  = hd.xsize;
        pcthd->ysize  = hd.ysize;

        if (rzxy>0.0) {
            pcthd->anydata[0] = (sWord)(rzxy*RZXY_RATE);
            pcthd->anydata[1] = RZXY_RATE;
            hd.kind |= HAS_RZXY;
        }

        fclose(fp);
        return hd;
    }

    ///////////////////////////////////////////////////////////////////////
    // Well Known ファイル
    //
    fseek(fp, 0, 0);
    Buffer buf = read_Buffer_data(fp, 32);

    // TIFF
    /*
    if (head[0]=='I' && head[1]=='I') {
        if (head[2]==0x2a && head[3]==0x00) {
            DEBUG_MODE PRINT_MESG("JBXL::readXHead: TIFFデータ形式\n");
            hd.kind = TIFF_DATA;
            fclose(fp);
            return hd;
        }
    }
    if (head[0]=='M' && head[1]=='M') {
        if (head[2]==0x00 && head[3]==0x2a) {
            DEBUG_MODE PRINT_MESG("JBXL::readXHead: TIFFデータ形式\n");
            hd.kind = TIFF_DATA;
            fclose(fp);
            return hd;
        }
    }*/

#ifdef  ENABLE_JPEG
    // JPEG
    if (isJPEGHeader(buf)) {
        DEBUG_MODE PRINT_MESG("JBXL::readXHead: JPEGデータ形式\n");
        hd.kind = JPEG_RGB_DATA;    // JPEG_RGB_DATA or JPEG_MONO_DATA
        free_Buffer(&buf);
        fclose(fp);
        return hd;
    }
#endif

    free_Buffer(&buf);

    ///////////////////////////////////////////////////////////////////////
    // Another Unknown File Format
    //
    DEBUG_MODE PRINT_MESG("JBXL::readXHead: 未知のデータ形式\n");
    memset(&hd, 0, sizeof(CmnHead));
    hd.kind  = UN_KNOWN_DATA;
    hd.lsize = fsz;

    fclose(fp);
    return hd;
}


/**
CmnHead  jbxl::readXHeadFile(const char* fn, CmnHead* chd, bool cnt=false)

データ種別を自動判定して，グラフィックデータを読み込み，Common 形式に変換する．

USERSET_DATAの場合は chd を指定する．また chdの kind にはオプションの情報も入れられる（現在はエンディアンのみ）

サポートしているデータ形式は, 
<ul>
<li>Common 形式  : Common 形式にしたがって読み込む．(CT_RGN_SLは未サポート)</li>
<li>Sun Raster　 : Common 形式に変換する．ヘッダは RAS_DATA になる</li>
<li>Moon(CT)　　 : Common 形式に変換する．ヘッダは MOON_DATA になる．</li>
<li>DICOM        : Common 形式に変換する．512x512xZ固定．ヘッダは DICOM_DATAになる．</li>
<li>USERSET_DATA : CmnHead* chd でヘッダ情報を指定して，読み込みを行う．ヘッダは USERSET_DATAになる．</li>
<li>Unkonwn 　　 : ファイルをそのまま，hd->grptrへ読み込む．ヘッダは UN_KNOWN_DATA になる．</li>
</ul>

ただし，UN_KNOWN_DATAの場合は CmnHaedの hd->kind, hd->lsize(ファイル長), hd->gptrのみ有効．

@param         fn   読み込むを行うファイル名．
@param[in,out] chd  USERSET_DATA指定の場合，ファイルのヘッダ情報を入れる．@n
                    またはファイルに関するオプション情報も指定できる（現在はエンディアンの情報のみ）．
@param         cnt  true で，スライス境界が分かる10枚以上の Common / USERSET_DATA 画像に進捗を表示する．
                    利用可能なカウンタがある場合に限る．

@return 読み込んだグラフィックデータを記述する共通ヘッダ．@n
        エラーなら kind = HEADER_NONE となる．またエラーの種類により xsizeが変化する．
@retval JBXL_GRAPH_OPFILE_ERROR  @b xsize ファイルオープンエラー．
@retval JBXL_GRAPH_MEMORY_ERROR  @b xsize メモリエラー．
@retval JBXL_GRAPH_CANCEL  @b xsize キャンセル by ユーザ

画素のバイト順：16bit の画素はホストのバイト順に変換する．Common 形式のその他の複数バイトの画素は，ファイルの並び（ビッグエンディアン）のまま格納する．
画素値は copyCmnHead2MSGraph() で得られる．
*/
CmnHead  jbxl::readXHeadFile(const char* fn, CmnHead* chd, bool cnt)
{
    FILE* fp;
    int   fsz;
    bool  no_ntoh = false;
    CmnHead hd;

    memset(&hd, 0, sizeof(CmnHead));
    hd.kind = HEADER_NONE;

    unsigned long length = file_size(fn);
    if (length==0) {
        hd.xsize = JBXL_GRAPH_NOFILE_ERROR;
        return hd;
    }
    if (length==(unsigned long)-1 || length==(unsigned long)-2) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }
    if (length>INT_MAX) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    fsz = (int)length;

    if ((fp=fopen(fn,"rb"))==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }

    ///////////////////////////////////////////////////////////////////////
    // オペレータ指定のデータ形式を確認（予めヘッダに情報が設定されている）
    //
    if (chd!=NULL) {
        // ファイルとCPUのエンディアンが同じ
        if (checkBit(chd->kind, HAS_LENDIAN) && is_little_endian()) {
            no_ntoh = true;
        }

        if ((chd->kind&0x00ff)==USERSET_DATA) {
            int result = prepareUserSetHeader(chd, length);
            if (result==0) hd = readUserSetData(fp, chd, cnt);
            else hd.xsize = result;
            fclose(fp);
            return hd;
        }
    }

    ///////////////////////////////////////////////////////////////////////
    // 共通ヘッダの読み込み
    //
    int hsz = sizeof(CmnHead_Entry);
    fseek(fp, 0, 0);
    size_t ret = fread(&hd.entry, hsz, 1, fp);
    hd.buf = NULL;
    hd.grptr = NULL;
    ntoh_st(&hd, 4);
    if (ret==0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        hd.kind  = HEADER_NONE;
        fclose(fp);
        return hd;
    }

    // Sun Raster
    if (hd.kind==RAS_MAGIC) {
        DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: Sun Rasterデータ形式\n");
        hd = readRasData(fp); 
        fclose(fp);
        return hd;
    }

    // Common形式
    hsz = commonHeaderSize(hd, length);
    if (hd.kind>0 && hd.kind<=NUM_KDATA && hsz!=0) {
        bool little_endian = chd!=NULL && checkBit(chd->kind, HAS_LENDIAN);
        readCommonPayload(fp, hd, hsz, cnt, little_endian);
        fclose(fp);
        return hd;
    }
    memset(&hd, 0, sizeof(CmnHead));

    ///////////////////////////////////////////////////////////////////////
    // Moon形式 16bit
    //
    hd = readMoonData(fp, fsz, no_ntoh);
    if ((hd.kind & 0x00ff)==MOON_DATA) {
        DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: Moonデータ形式\n");
        fclose(fp);
        return hd;
    }
    memset(&hd, 0, sizeof(CmnHead));

    ///////////////////////////////////////////////////////////////////////
    // DICOMファイル
    //
    MSGraph<sWord> vp = readDicomData(fp, fsz);
    if (vp.gp!=NULL) {
        DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: DICOMデータ形式\n");
        hd.kind  = DICOM_DATA;
        hd.xsize = vp.xs;
        hd.ysize = vp.ys;
        hd.zsize = vp.zs;
        hd.depth = 16;
        hd.bsize = sizeof(CTHead);
        hd.lsize = vp.xs*vp.ys*vp.zs*2;
        hd.buf   = (uByte*)malloc(hd.bsize);
        hd.grptr = (uByte*)vp.gp;
        if (hd.buf==NULL) {
            vp.free();
            init_CmnHead(&hd);
            hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
            fclose(fp);
            return hd;
        }
                
        CTHead* pcthd = (CTHead*)hd.buf;
        memset(pcthd, 0, hd.bsize);
        pcthd->xsize  = (sWord)hd.xsize;
        pcthd->ysize  = (sWord)hd.ysize;
        //pcthd->ctmin  = 0;
        //pcthd->ctmax  = 0;
        //pcthd->cutup  = 0;
        //pcthd->cutdown  = 0;
        //pcthd->cutleft  = 0;
        //pcthd->cutright = 0;
        
        if (vp.RZxy>0.0) {
            pcthd->anydata[0] = (sWord)(vp.RZxy*RZXY_RATE);
            pcthd->anydata[1] = RZXY_RATE;
            hd.kind |= HAS_RZXY;
        }

        if (!no_ntoh) {
            sWord* wptr = (sWord*)hd.grptr;
            for (int i=0; i<hd.xsize*hd.ysize*hd.zsize; i++) {
                wptr[i] = ntohs(wptr[i]);
            }
        }

        fclose(fp);
        return hd;
    }

    ///////////////////////////////////////////////////////////////////////
    // Well Known ファイル
    //
    fseek(fp, 0, 0);
    Buffer buf = read_Buffer_data(fp, 32);

    ///////////////////////////////////////////////////////////////////////
    // TIFF
    /*
    size_t ret = fread(head, 32, 1, fp);
    if (ret==0) {
        hd.xsize = JBXL_FILE_READ_ERROR;
        hd.kind  = HEADER_NONE;
        fclose(fp);
        return hd;
    }
    if (head[0]=='I' && head[1]=='I') {
        if (head[2]==0x2a && head[3]==0x00) {
            DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: TIFFデータ形式\n");
            hd.kind = TIFF_DATA;
            //fclose(fp);
            //return hd;
        }
    }
    if (head[0]=='M' && head[1]=='M') {
        if (head[2]==0x00 && head[3]==0x2a) {
            DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: TIFFデータ形式\n");
            hd.kind = TIFF_DATA;
            //fclose(fp);
            //return hd;
        }
    }*/

#ifdef  ENABLE_JPEG
    // JPEG
    if (isJPEGHeader(buf)) {
        DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: JPEGデータ形式\n");
        JPEGImage jpg = readJPEGData(fp);
        hd = JPEGImage2CmnHead(jpg);

        if (hd.zsize==1) hd.kind = JPEG_MONO_DATA;
        jpg.free();
        free_Buffer(&buf);
        fclose(fp);
        return hd;
    }
#endif

    free_Buffer(&buf);

    ///////////////////////////////////////////////////////////////////////
    // 解析不能．データのまま読み込み　UN_KNOWN_DATA
    //
    DEBUG_MODE PRINT_MESG("JBXL::readXHeadFile: 未知のデータ形式\n");
    memset(&hd, 0, sizeof(CmnHead));

    hd.grptr = (uByte*)malloc(fsz);
    if (hd.grptr==NULL) {
        hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
        hd.kind  = HEADER_NONE;
        fclose(fp);
        return hd;
    }
    memset(hd.grptr, 0, fsz);

    fseek(fp, 0, 0);
    ret = fread(hd.grptr, fsz, 1, fp);
    if (ret>0) {
        hd.kind  = UN_KNOWN_DATA;
        hd.lsize = fsz;
    }
    else {
        hd.xsize = JBXL_FILE_READ_ERROR;
        hd.kind  = HEADER_NONE;
    }

    fclose(fp);
    return hd;
}


/**
CmnHead  jbxl::readCmnHeadFile(const char* fn, CmnHead* chd, bool cnt=false)

データ種別を chdで指定して，グラフィックデータを読み込み，Common 形式に変換する．

サポートしているデータ形式は, 
<ul>
<li>Common 形式  : Common 形式にしたがって読み込む．(CT_RGN_SLは未サポート)</li>
<li>Sun Raster　 : Common 形式に変換する．ヘッダは RAS_DATA になる</li>
<li>Moon(CT)　　 : Common 形式に変換する．ヘッダは MOON_DATA になる．</li>
<li>DICOM        : Common 形式に変換する．512x512xZ固定．ヘッダは DICOM_DATAになる．</li>
<li>USERSET_DATA : CmnHead* chd でヘッダ情報を指定して，読み込みを行う．ヘッダは USERSET_DATAになる．</li>
<li>Jpeg         : Common 形式に変換する．ヘッダは JPEG_RGB_DATAになる．ただしモノクロJPEGの場合は JPEG_MONO_DATA</li>
<li>Tiff         : 未サポート．Common 形式に変換する．ヘッダは TIFF_DATAになる．</li>
</ul>

@param         fn   読み込むを行うファイル名．
@param[in,out] chd  ファイルのヘッダ情報を入れる．
@param         cnt  true で，スライス境界が分かる10枚以上の Common / USERSET_DATA 画像に進捗を表示する．
                    利用可能なカウンタがある場合に限る．

@return 読み込んだグラフィックデータを記述する共通ヘッダ．@n
        エラーなら kind = HEADER_NONE となる．またエラーの種類により xsizeが変化する．
@retval JBXL_GRAPH_OPFILE_ERROR  @b xsize ファイルオープンエラー．
@retval JBXL_GRAPH_MEMORY_ERROR  @b xsize メモリエラー．
@retval JBXL_GRAPH_CANCEL  @b xsize キャンセル by ユーザ

画素のバイト順：16bit の画素はホストのバイト順に変換する．Common 形式のその他の複数バイトの画素は，ファイルの並び（ビッグエンディアン）のまま格納する．
画素値は copyCmnHead2MSGraph() で得られる．
*/
CmnHead  jbxl::readCmnHeadFile(const char* fn, CmnHead* chd, bool cnt)
{
    FILE* fp;
    int   kind, fsz;
    bool  no_ntoh = false;
    CmnHead hd;

    memset(&hd, 0, sizeof(CmnHead));
    hd.kind  = HEADER_NONE;
    hd.xsize = JBXL_GRAPH_HEADER_ERROR;

    if (chd==NULL) return hd;

    unsigned long length = file_size(fn);
    if (length==0) {
        hd.xsize = JBXL_GRAPH_NOFILE_ERROR;
        return hd;
    }
    if (length==(unsigned long)-1 || length==(unsigned long)-2) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }
    if (length>INT_MAX) {
        hd.xsize = JBXL_GRAPH_HEADER_ERROR;
        return hd;
    }
    fsz = (int)length;

    if ((fp=fopen(fn,"rb"))==NULL) {
        hd.xsize = JBXL_GRAPH_OPFILE_ERROR;
        return hd;
    }

    // ファイルとCPUのエンディアンが同じ
    if (checkBit(chd->kind, HAS_LENDIAN) && is_little_endian()) {
        no_ntoh = true;
    }
    kind = chd->kind & 0x00ff;

    // オペレータ指定のデータ形式．
    if (kind==USERSET_DATA) {
        int result = prepareUserSetHeader(chd, length);
        if (result==0) hd = readUserSetData(fp, chd, cnt);
        else hd.xsize = result;
        fclose(fp);
        return hd;
    }

    // DICOMファイル．
    else if (kind==DICOM_DATA) {
        MSGraph<sWord> vp = readDicomData(fp, fsz);
        if (vp.gp!=NULL) {
            DEBUG_MODE PRINT_MESG("JBXL::readCmnHeadFile: DICOMデータ形式\n");
            hd.kind  = DICOM_DATA;
            hd.xsize = vp.xs;
            hd.ysize = vp.ys;
            hd.zsize = vp.zs;
            hd.depth = 16;
            hd.bsize = sizeof(CTHead);
            hd.lsize = vp.xs*vp.ys*vp.zs*2;
            hd.buf   = (uByte*)malloc(hd.bsize);
            hd.grptr = (uByte*)vp.gp;
            if (hd.buf==NULL) {
                vp.free();
                init_CmnHead(&hd);
                hd.xsize = JBXL_GRAPH_MEMORY_ERROR;
                fclose(fp);
                return hd;
            }
                
            CTHead* pcthd = (CTHead*)hd.buf;
            memset(pcthd, 0, hd.bsize);
            pcthd->xsize  = (sWord)hd.xsize;
            pcthd->ysize  = (sWord)hd.ysize;
            //pcthd->ctmin  = 0;
            //pcthd->ctmax  = 0;
            //pcthd->cutup  = 0;
            //pcthd->cutdown  = 0;
            //pcthd->cutleft  = 0;
            //pcthd->cutright = 0;

            if (vp.RZxy>0.0) {
                pcthd->anydata[0] = (sWord)(vp.RZxy*RZXY_RATE);
                pcthd->anydata[1] = RZXY_RATE;
                hd.kind |= HAS_RZXY;
            }

            if (!no_ntoh) {
                sWord* wptr = (sWord*)hd.grptr;
                for (int i=0; i<hd.xsize*hd.ysize*hd.zsize; i++) {
                    wptr[i] = ntohs(wptr[i]);
                }
            }
        }
        else {
            init_CmnHead(&hd);
            hd.xsize = vp.state!=0 ? vp.state : JBXL_GRAPH_HEADER_ERROR;
        }
    }

    // Sun Raster
    else if (kind==RAS_DATA) {
        DEBUG_MODE PRINT_MESG("JBXL::readCmnHeadFile: Sun Rasterデータ形式\n");
        hd = readRasData(fp); 
    }
    
    // Moon形式 16bit
    else if (kind==MOON_DATA) {
        DEBUG_MODE PRINT_MESG("JBXL::readCmnHeadFile: Moonデータ形式\n");
        hd = readMoonData(fp, fsz, no_ntoh);
    }

#ifdef  ENABLE_JPEG
    // JPEG
    else if (kind==JPEG_RGB_DATA || kind==JPEG_MONO_DATA) {
        DEBUG_MODE PRINT_MESG("JBXL::readCmnHeadFile: JPEGデータ形式\n");
        JPEGImage jpg = readJPEGData(fp);
        hd = JPEGImage2CmnHead(jpg);
        jpg.free();
    }
#endif

    // TIFF
    /*else if (kind == TIFF_DATA) {

    }*/

    // Common形式 
    else if (kind!=UN_KNOWN_DATA) {
        // データ読み取りでは hd.lsize==0 のファイルサイズ無効（CT_RGN_SL）はまだサポートされていない
        DEBUG_MODE PRINT_MESG("JBXL::readCmnHeadFile: Commonデータ形式\n");

        int hsz = sizeof(CmnHead_Entry);
        fseek(fp, 0, 0);
        size_t ret = fread(&hd.entry, hsz, 1, fp);
        hd.buf = NULL;
        hd.grptr = NULL;
        ntoh_st(&hd, 4);
        if (ret==0) {
            hd.xsize = JBXL_FILE_READ_ERROR;
            hd.kind  = HEADER_NONE;
            fclose(fp);
            return hd;
        }
        hsz = commonHeaderSize(hd, length);
        readCommonPayload(fp, hd, hsz, cnt, checkBit(chd->kind, HAS_LENDIAN)!=0);
    }

    else {
        PRINT_MESG("JBXL::readCmnHeadFile: 未知のデータ形式が指定された．(%04x, %04x)\n", chd->kind, (uWord)kind);
    }

    fclose(fp);
    return hd;
}


/**
共通形式と CT(MOON) 形式で保存するデータを検査して，出力する画素データの大きさ（バイト）を求める．
CT(MOON) 形式の画素は常に 16bit で，1面だけを保存できる（読み込みも 1面だけ）．

@param       hd     保存するデータ．NULL は不可．変更しない
@param[out]  dsize  出力する画素データの大きさ．他の形式とサポートしていない種別の場合は 0
@return 0．エラーの場合は JBXL_GRAPH_NODATA_ERROR，JBXL_GRAPH_IVDARG_ERROR
*/
static int checkWriteCmnHead(const CmnHead* hd, int* dsize)
{
    int  kind = hd->kind & 0x00ff;
    bool moon = kind==MOON_DATA || kind==USERSET_DATA;

    *dsize = 0;
    if (!moon && kind!=CT_DATA && kind!=CT_3DM && kind!=CT_3D_VOL) return 0;
    if (hd->grptr==NULL) return JBXL_GRAPH_NODATA_ERROR;

    CmnHead size = *hd;
    if (size.zsize<=0) size.zsize = 1;
    if (size.depth<=0) size.depth = 16;
    if (size.depth>64) return JBXL_GRAPH_IVDARG_ERROR;
    if (moon && (size.depth>32 || size.zsize!=1 || size.xsize>SWORDMAX || size.ysize>SWORDMAX)) return JBXL_GRAPH_IVDARG_ERROR;

    unsigned int need = cmn_image_data_size(&size);         // 元データの大きさ．桁あふれする場合は 0
    if (need==0 || (hd->lsize!=0 && hd->lsize<need)) return JBXL_GRAPH_IVDARG_ERROR;

    if (moon) size.depth = 16;
    unsigned int out = cmn_image_data_size(&size);
    if (out==0 || out>INT_MAX-sizeof(CmnHead_Entry)-sizeof(CTHead)) return JBXL_GRAPH_IVDARG_ERROR;     // 戻り値は int

    *dsize = (int)out;
    return 0;
}


/**
int  jbxl::writeCmnHeadFile(const char* fn, CmnHead* hd, bool cnt)

共通画像データをCTファイルとして保存する．

元の共通画像データのヘッダ種別が MOON_DATA または USERSET_DATAの場合は CT(MOON)形式で保存する．@n
RAS_DATA, JPEG_RGB_DATA, JPEG_MONO_DATA, TIFF_DATAの場合はそれぞれの形式で保存する．(TIFF_DATAは未サポート) @n
CT_DATA, CT_3DM, CT_3D_VOL 場合はそのまま共通形式 (ヘッダはそのまま)で保存する．

サポートしているヘッダ種別は @n
@b CT_DATA, @b USERSET_DATA, @b CT_3DM, @b CT_3D_VOL, @b RAS_DATA, @b MOON_DATA, @b JPEG_RGB_DATA, @b JPEG_MONO_DATA, @b JPEG16_XXX_DATA

ヘッダに必要な情報は
@b hd->kind, @b xsize, @b ysize, @b zsize, @b depth, @b grptr, (buf)　　　　( )は省略可.

@param  fn   保存するファイル名．
@param  hd   保存するデータを既述した共通ヘッダ．lsize が 0 の場合はエラーになる．zsize, depth, lsize の扱いは writeCmnHeadData() と同じ．
@param  cnt  仮想カウンタを使用するか？

データの検査で見つかるエラーの場合と，サポートしていないヘッダ種別の場合は，ファイルを作らない（既にあるファイルも変わらない）．書き込みの途中のエラーとキャンセルの場合は，不完全なファイルが残る．

@retval >0   書き込んだサイズ．
@retval 0    JPEG 形式での正常終了．
@retval JBXL_GRAPH_IVDARG_ERROR  引数不正．画像の大きさ，画素深度，データ長が不正な場合を含む．
@retval JBXL_GRAPH_NODATA_ERROR  hd->grptr が NULL．
@retval JBXL_FILE_WRITE_ERROR    書き込みエラー．
@retval JBXL_GRAPH_MEMORY_ERROR  メモリエラー．
@retval JBXL_GRAPH_OPFILE_ERROR  ファイルオープンエラー．
@retval JBXL_GRAPH_WRFILE_ERROR  書き込みファイルサイズ不一致，またはサポートしていないヘッダ種別
@retval JBXL_GRAPH_RDFILE_ERROR  書き込みファイルの再読み取り不可
@retval JBXL_GRAPH_HEADER_ERROR  書き込みファイルのヘッダ異常，または hd->kind が UN_KNOWN_DATA
@retval JBXL_GRAPH_IVDCOLOR_ERROR  JPEG 形式で保存できない画像（面の数や画素深度が合わない，データが無いなど）
@retval JBXL_GRAPH_CANCEL        キャンセル
*/
int  jbxl::writeCmnHeadFile(const char* fn, CmnHead* hd, bool cnt)
{
    CmnHead cmd;
    FILE* fp;
    int  csize, dsize;

    if (fn==NULL || hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    int  kind = hd->kind & 0x0ff;
    if (kind==UN_KNOWN_DATA) return JBXL_GRAPH_HEADER_ERROR;
    if (hd->lsize==0) return JBXL_GRAPH_IVDARG_ERROR;

    // ファイルを作る前に検査する
#ifdef  ENABLE_JPEG
    if (kind==JPEG_RGB_DATA   || kind==JPEG_MONO_DATA   || kind==JPEG_ARGB_DATA || kind==JPEG_RGBA_DATA ||
        kind==JPEG16_RGB_DATA || kind==JPEG16_ARGB_DATA || kind==JPEG16_RGBA_DATA) {
        JPEGImage jpg = CmnHead2JPEGImage(*hd);
        csize = writeJPEGFile(fn, &jpg, 100);       // 変換に失敗した場合は，ファイルを作らずにエラーを返す
        jpg.free();
        return csize;
    }
#endif
    if (kind==RAS_DATA) {
        int ret = checkWriteRasData(hd, 8);
        if (ret<0) return ret;
    }
    else {
        int ret = checkWriteCmnHead(hd, &dsize);
        if (ret<0) return ret;
        if (dsize==0) {
            PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：サポートしていないヘッダタイプ %d\n", hd->kind);
            return JBXL_GRAPH_WRFILE_ERROR;
        }
    }

    if ((fp=fopen(fn,"wb"))==NULL) {
        PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：ファイルオープン失敗\n");
        return JBXL_GRAPH_OPFILE_ERROR;
    }
    DEBUG_MODE PRINT_MESG("JBXL::writeCmnHeadFile: ファイル種別 = %d で書き込み中．%dx%dx%d\n", hd->kind, hd->xsize, hd->ysize, hd->zsize);

    // Write File
    csize = writeCmnHeadData(fp, hd, cnt);
    if (fclose(fp)!=0 && csize>=0) csize = JBXL_FILE_WRITE_ERROR;
    if (csize<0) return csize;
    
    // SUN RASTER
    if (kind==RAS_DATA) return csize;

    // TIFF
    //if (kind==TIFF_DATA) return csize;

    // 書き込みチェック
    int fsz = (int)file_size(fn);
    if (fsz!=csize) {
        PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：書き込みファイルのサイズが合わない %d != %d\n", csize, fsz);
        return JBXL_GRAPH_WRFILE_ERROR;
    }
    if (kind==MOON_DATA || kind==USERSET_DATA) return csize;        // CT(MOON) 形式には共通ヘッダが無い

    if ((fp=fopen(fn,"rb"))==NULL) {
        PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：ファイル検査：再オープン失敗\n");
        return JBXL_GRAPH_RDFILE_ERROR;
    }
 
    size_t num = fread((sByte*)&cmd.entry, sizeof(CmnHead_Entry), 1, fp);
    fclose(fp);
    if (num!=1) {
        PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：ファイルヘッダ検査：ヘッダ異常\n");
        return JBXL_FILE_READ_ERROR;
    }
    ntoh_st(&cmd.entry, 4);
    if (cmd.xsize!=hd->xsize || cmd.ysize!=hd->ysize || cmd.zsize!=hd->zsize ||
        cmd.bsize!=sizeof(CTHead) || cmd.lsize!=hd->lsize || cmd.depth!=hd->depth || cmd.kind!=hd->kind) {
        PRINT_MESG("JBXL::writeCmnHeadFile: ERROR：ファイルヘッダ検査：ヘッダ異常\n");
        return JBXL_GRAPH_HEADER_ERROR;
    }

    return  csize;
}


/**
int  jbxl::writeCmnHeadData(File* fp, CmnHead* hd, bool cnt)
 
共通画像データをファイルとして保存する．

元の共通画像データのヘッダ種別が MOON_DATA または USERSET_DATAの場合は CT(MOON)形式で保存する．@n
RAS_DATA, JPEG_RGB_DATA, JPEG_MONO_DATA, TIFF_DATAの場合はそれぞれの形式で保存する．(TIFF_DATAは未サポート)@n
CT_DATA, CT_3DM, CT_3D_VOL 場合はそのまま共通形式(ヘッダ種別はそのまま)で保存する．@n
カウンタサポートあり．

16bit の画素はホストのバイト順，それ以外の複数バイトの画素はビッグエンディアンとみなす．共通形式では，画素をそのままの深度で保存する．
CT(MOON)形式の画素は 16bit である．8bit の画素は値をそのまま 16bit にし，16bit を超える画素は上位 16bit を保存する．
CT(MOON)形式で保存できるのは 1面だけで，xsize と ysize は 32767 以下，depth は 32 以下でなければならない．

共通形式の CT のヘッダには，hd->buf の先頭の sizeof(CTHead) バイトまでを使用する．足りない部分は 0 にし，buf が無い場合は xsize と ysize だけを設定する．
ファイル上の bsize は，常に sizeof(CTHead) になる．CT(MOON)形式の場合は，hd->buf を使用しない．

サポートしているヘッダ種別は @n
@b CT_DATA, @b USERSET_DATA, @b CT_3DM, @b CT_3D_VOL, @b RAS_DATA, @b MOON_DATA, @b JPEG_RGB_DATA, @b JPEG_MONO_DATA

ヘッダに必要な情報は @n
@b hd->kind, @b xsize, @b ysize, @b zsize, @b depth, @b grptr, (buf)　　　　( )は省略可.

@param  fp   保存するファイルの識別子．
@param  hd   保存するデータを既述した共通ヘッダ．zsize と depth が 0 以下の場合は，1 と 16 に変更する．共通形式と CT(MOON) 形式では，lsize を画素のデータの
             大きさに変更する．lsize は，その大きさ以上か，0（指定しない）でなければならない．
@param  cnt  仮想カウンタを使用するか？

@retval >0  書き込んだサイズ．
@retval 0   JPEG 形式での正常終了，またはサポートしていないヘッダ種別
@retval JBXL_GRAPH_IVDARG_ERROR  引数不正．画像の大きさ，画素深度，データ長が不正な場合を含む
@retval JBXL_GRAPH_NODATA_ERROR  hd->grptr が NULL
@retval JBXL_FILE_WRITE_ERROR    書き込みエラー
@retval JBXL_GRAPH_HEADER_ERROR  ヘッダエラー
@retval JBXL_GRAPH_MEMORY_ERROR  メモリエラー
@retval JBXL_GRAPH_CANCEL  キャンセル
*/
int  jbxl::writeCmnHeadData(FILE* fp, CmnHead* hd, bool cnt)
{
    CTHead  chd;
    CmnHead cmd;
    CVCounter* counter = NULL;
    sByte* ptr;
    int i;
    int csize, dsize;

    if (fp==NULL || hd==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    int kind = hd->kind & 0x00ff;
    if (kind==UN_KNOWN_DATA) return JBXL_GRAPH_HEADER_ERROR;

    // SUN RASTER
    if (kind==RAS_DATA) {
        //csize = writeRasData(fp, hd, hd->depth);
        csize = writeRasData(fp, hd, 8);
        return csize;
    }

#ifdef  ENABLE_JPEG
    // JPEG
    if (kind==JPEG_RGB_DATA   || kind==JPEG_MONO_DATA   || kind==JPEG_ARGB_DATA || kind==JPEG_RGBA_DATA ||
        kind==JPEG16_RGB_DATA || kind==JPEG16_ARGB_DATA || kind==JPEG16_RGBA_DATA) {
        JPEGImage jpg = CmnHead2JPEGImage(*hd);
        csize = writeJPEGData(fp, &jpg, 100);
        jpg.free();
        return csize;
    }
#endif

// Not Implement yet
#ifdef  ENABLE_PGN
    // PNG
#endif

    // TIFF
    /*if (kind==TIFF_DATA) {
        csize = 
        return csize;
    }*/

    // TGA


    ////////////////////////////////////////////////////////////////////////
    // CT : ヘッダの準備
    int ret = checkWriteCmnHead(hd, &dsize);        // dsize は書き込む画素データの大きさ
    if (ret<0) return ret;
    if (dsize==0) {
        PRINT_MESG("JBXL::writeCmnHeadData: サポートしていないヘッダタイプ %d\n", hd->kind);
        return 0;
    }

    if (hd->zsize<=0) hd->zsize = 1;
    if (hd->depth<=0) hd->depth = 16;
    hd->lsize = cmn_image_data_size(hd);

    bool moon = kind==MOON_DATA || kind==USERSET_DATA;
    ptr = (sByte*)malloc(dsize);
    if (ptr==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    memset(ptr, 0, dsize);
    memset(&chd, 0, sizeof(CTHead));

    // CTHead chd を作る．
    if (!moon) {
        DEBUG_MODE {
            PRINT_MESG("JBXL::writeCmnHeadData: CTデータ\n");
            PRINT_MESG("JBXL::writeCmnHeadData: ヘッダバッファ bsize = %d\n", hd->bsize);
            PRINT_MESG("JBXL::writeCmnHeadData: データサイズ   lsize = %d\n", hd->lsize);
            PRINT_MESG("JBXL::writeCmnHeadData: サイズ         %dx%dx%d %d\n", hd->xsize, hd->ysize, hd->zsize, hd->depth);
        }
        if (hd->buf!=NULL && hd->bsize>0) {
            memcpy(&chd, hd->buf, Min(hd->bsize, (unsigned int)sizeof(CTHead)));
        }
        else {
            chd.xsize = (sWord)Min(hd->xsize, SWORDMAX);
            chd.ysize = (sWord)Min(hd->ysize, SWORDMAX);
        }
        chd.anydata[2] += TempBase;
        hton_st(&chd, 2);

        memcpy(ptr, hd->grptr, hd->lsize);
    }
    else {
        chd.xsize   = htons((sWord)hd->xsize);      // 他の項目は 0
        chd.ysize   = htons((sWord)hd->ysize);

        if (hd->depth==16) {
            memcpy(ptr, hd->grptr, dsize);
        }
        else {
            int bytes = (hd->depth+7)/8;
            for (i=0; i<hd->xsize*hd->ysize; i++) {
                const uByte* px = hd->grptr + (size_t)i*bytes;
                uWord value = bytes==1 ? px[0] : (uWord)((px[0]<<8) | px[1]);   // 16bit を超える場合は上位 16bit
                memcpy(ptr+(size_t)i*2, &value, 2);
            }
        }
    }

    ////////////////////////////////////////////////////////////////////////
    // データ書き込み
    csize = 0;
    bool ok = true;
    // 共通ヘッダ書き込み
    if (!moon) {
        // カウンタ
        if (hd->zsize>=10 && cnt) {
            counter = GetUsableGlobalCounter();
            if (counter!=NULL) {
                //counter->SetTitle("Commonファイル書き込み中");
                counter->SetMax((hd->zsize+1)/10);
                counter->SetPos(1);
            }
        }

        cmd = *hd;
        cmd.grptr = NULL;
        cmd.bsize = sizeof(CTHead);
        hton_st(&cmd, 4);
        csize = sizeof(CmnHead_Entry);
        ok = fwrite(&cmd.entry, csize, 1, fp)==1;
    }

    // CTヘッダ書き込み
    if (ok) ok = fwrite(&chd, sizeof(CTHead), 1, fp)==1;
    csize += sizeof(CTHead);

    // 本体データ書き込み
    if (moon || hd->depth==16) hton_ar((sWord*)ptr, dsize);     // それ以外の画素はファイルの並びのまま

    if (counter==NULL) {
        if (ok) ok = fwrite(ptr, dsize, 1, fp)==1;
        csize += dsize;
    }
    else {
        int psize = dsize/hd->zsize;        // 出力する 1面の大きさ
        for (i=0; i<hd->zsize && ok; i++) {
            ok = fwrite(ptr+(size_t)i*psize, psize, 1, fp)==1;
            csize += psize;
            if (i%10==0) {
                counter->StepIt();
                if (counter->isCanceled()) {    // キャンセル
                    free(ptr);
                    return JBXL_GRAPH_CANCEL;
                }
            }
        }
    }

    free(ptr);
    if (counter!=NULL) counter->PutFill();
    if (!ok) return JBXL_FILE_WRITE_ERROR;

    return  csize;
}


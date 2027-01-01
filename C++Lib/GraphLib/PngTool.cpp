/**
@brief    libpng を使った PNG 画像の読み込みと書き出し (ファイル，メモリ)
@file
@version  0.9
@date     2024/07/21
@author   Fumi.Iseki (C)

画像の大きさなどの上限を指定して読み込む関数もある．

@attention
*/

#include "PngTool.h"

#ifdef ENABLE_PNG


using namespace jbxl;



/**
void  PNGImage::init(void) 

メンバ変数を初期化する．
*/
void  PNGImage::init(void) 
{ 
    xs = ys = col = length = 0;
    state = 0;
    type  = 0;
    gp    = NULL;

    strct = NULL;
    info  = NULL;
    
    return;
}


/**
bool  PNGImage::isNull(void) 

グラフィックデータを持いないか？

@retval true   持っていない
@retval false  持っている
*/
bool  PNGImage::isNull(void) 
{   
    if (gp==NULL) return true; 
    return false;
}


/**
void  PNGImage::clear(void) 
*/
void  PNGImage::clear(void) 
{
    if (gp!=NULL) memset(gp, 0, length);
    return;
}


/**
void  PNGImage::fill(uByte v) 

全ての画素の全成分を v にする．データが無い場合は何もしない．
@param  v  設定する値
*/
void  PNGImage::fill(uByte v) 
{
    if (gp!=NULL) memset(gp, v, length);
    return;
}


/**
void  PNGImage::free(void) 

グラフィックデータを開放する
*/
void  PNGImage::free(void) 
{  
    if (gp!=NULL) ::free(gp);
    gp = NULL;
    return;
}


/**
void   PNGImage::getm(int x, int y, int c)

x*y*c のグラフィックデータ領域を確保し，0 にする．既に持っているデータは解放しない．

@param  x  横の画素数
@param  y  縦の画素数
@param  c  成分の数
*/
void   PNGImage::getm(int x, int y, int c)
{
    gp = NULL;      // 既に持っているデータは解放しない (浅いコピーで共有している場合があるため)

    if (x<=0 || y<=0 || c<=0 || x>INT_MAX/y || x*y>INT_MAX/c) {
        length = 0;
        xs = ys = col = 0;
        state = JBXL_GRAPH_IVDARG_ERROR;
        return;
    }

    xs  = x;
    ys  = y;
    col = c;
    length = xs*ys*col;

    gp = (uByte*)malloc(length);
    if (gp==NULL) {
        length = 0;
        xs = ys = col = 0;
        state = JBXL_GRAPH_MEMORY_ERROR;
        return;
    }

    memset(gp, 0, length);

    return;
}


/**
void  PNGImage::readData(FILE* fp)

PNGファイルを読み込んで，PNGImage Class へデータを格納する．
readData(fp, NULL) と同じ（libpng の既定の制限だけを使う）．

@param  fp  読み込むファイルの記述子

終了時に @b state に情報が入る．

state: JBXL_NORMAL                正常終了 @n
state: JBXL_ERROR                 初期化エラー @n
state: JBXL_GRAPH_OPFILE_ERROR    ファイルディスクリプタ― が NULL @n
state: JBXL_GRAPH_HEADER_ERROR    不正ファイル（PNGファイルでない？，大きさが不正）@n
state: JBXL_GRAPH_MEMORY_ERROR    メモリエラー @n
state: JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数 @n
state: JBXL_FILE_READ_ERROR       読み込みエラー（壊れたファイル） @n
*/
void  PNGImage::readData(FILE* fp)
{
    readData(fp, NULL);
}


/**
void  PNGImage::readData(FILE* fp, const PNGCheckLimit* lim)

PNGファイルを資源の制限 lim 付きで読み込んで，PNGImage Class へデータを格納する．
読み込みの本体は read_png_fp_limit()（gLib/image_check.c）．画像の大きさを検査してから画像の領域を確保する．
信頼できない PNG ファイルを読む場合は lim を指定すること（png_init_check_limit() で既定値を設定してから変更する）．

@param  fp   読み込むファイルの記述子
@param  lim  制限値（幅・高さ，画像データの大きさ，libpng の確保の合計，補助チャンク）．NULL の場合は libpng の既定の制限だけ．

終了時に @b state に情報が入る．

state: JBXL_NORMAL                正常終了 @n
state: JBXL_ERROR                 libpng の初期化エラー（lim が NULL の場合） @n
state: JBXL_GRAPH_OPFILE_ERROR    ファイルディスクリプタ― が NULL @n
state: JBXL_GRAPH_HEADER_ERROR    不正ファイル（PNGファイルでない？，大きさが不正）@n
state: JBXL_GRAPH_MEMORY_ERROR    メモリエラー（lim->max_alloc を超える場合，lim を指定した libpng の初期化での確保の失敗を含む） @n
state: JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数 @n
state: JBXL_GRAPH_IVDDATA_ERROR   lim の大きさの制限を超える @n
state: JBXL_FILE_READ_ERROR       読み込みエラー（壊れたファイル） @n
*/
void  PNGImage::readData(FILE* fp, const PNGCheckLimit* lim)
{
    init();         // 既に持っているデータは解放しない
    if (fp==NULL) {
        state = JBXL_GRAPH_OPFILE_ERROR;
        return;
    }

    // ヘッダチェック
    unsigned char png_sig[PNG_SIGNATURE_SIZE];
    unsigned int sz = (unsigned int)fread(png_sig, 1, PNG_SIGNATURE_SIZE, fp);
    if (sz!=PNG_SIGNATURE_SIZE || png_sig_cmp(png_sig, 0, PNG_SIGNATURE_SIZE)) {
        state = JBXL_GRAPH_HEADER_ERROR;
        return;
    }

    // libpng の setjmp/longjmp は read_png_fp_limit() の中で閉じている
    PNGReadImage img;
    int ret = read_png_fp_limit(fp, PNG_SIGNATURE_SIZE, lim, &img);
    type = (uByte)img.type;
    if (ret!=JBXL_NORMAL) {
        xs = ys = col = length = 0;
        state = ret;
        return;
    }
    xs  = img.xs;
    ys  = img.ys;
    col = img.col;
    length = xs*ys*col;     // read_png_fp_limit() で INT_MAX 以下を確認済み
    gp  = (uByte*)img.gp;
    state = JBXL_NORMAL;

    return;
}


/**
int  PNGImage::writeData(FILE* fp)

png の画像データを fpに書き出す．

@param  fp     ファイル記述子

@retval JBXL_NORMAL                正常終了
@retval JBXL_ERROR                 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルディスクリプタ― が NULL
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    png にデータが無い
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_IVDARG_ERROR    大きさが不正
@retval JBXL_FILE_WRITE_ERROR      書き込みエラー
*/
int  PNGImage::writeData(FILE* fp)
{
    if (fp==NULL) {
        state = JBXL_GRAPH_OPFILE_ERROR;
        return state;
    }
    if (state!=JBXL_NORMAL || gp==NULL) {
        state = JBXL_GRAPH_NODATA_ERROR;
        return state;
    }
    if (xs<=0 || ys<=0 || col<=0 || (long long)xs*ys*col>(long long)length) {
        state = JBXL_GRAPH_IVDARG_ERROR;
        return state;
    }

    if      (col==1) type = PNG_COLOR_TYPE_GRAY;
    else if (col==2) type = PNG_COLOR_TYPE_GA;
    else if (col==3) type = PNG_COLOR_TYPE_RGB;
    else if (col==4) type = PNG_COLOR_TYPE_RGBA;
    else {
        state = JBXL_GRAPH_IVDCOLOR_ERROR;
        return state;
    }

    // 行へのポインタの配列．libpng の longjmp 後も使うので volatile にする．
    uByte** volatile datap = (uByte**)malloc(sizeof(uByte*)*ys);
    if (datap==NULL) {
        state = JBXL_GRAPH_MEMORY_ERROR;
        return state;
    }
    memset(datap, 0, sizeof(uByte*)*ys);

    int len = xs*col;
    for (int j=0; j<ys; j++) {
        datap[j] = (uByte*)malloc(len);
        if (datap[j]==NULL) {
            for (int i=0; i<j; i++) ::free(datap[i]);
            ::free(datap);
            state = JBXL_GRAPH_MEMORY_ERROR;
            return state;
        }
        memcpy(datap[j], gp + j*len, len);
    }

    strct = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (strct!=NULL) {
        info = png_create_info_struct(strct);
        if (info==NULL) {
            png_destroy_write_struct(&strct, NULL);
            strct = NULL;
        }
    }
    if (strct==NULL) {
        for (int j=0; j<ys; j++) ::free(datap[j]);
        ::free(datap);
        state = JBXL_ERROR;
        return state;
    }

    // libpng のエラー（書き込み失敗など）はここに戻る．
    if (setjmp(png_jmpbuf(strct))) {
        png_destroy_write_struct(&strct, &info);
        strct = NULL;
        info  = NULL;
        for (int j=0; j<ys; j++) ::free(datap[j]);
        ::free(datap);
        state = JBXL_FILE_WRITE_ERROR;
        return state;
    }

    png_init_io(strct, fp);
    png_set_IHDR(strct, info, xs, ys, 8, type, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_set_rows(strct, info, datap);
    png_write_png(strct, info, PNG_TRANSFORM_IDENTITY, NULL);

    png_destroy_write_struct(&strct, &info);
    strct = NULL;
    info  = NULL;
    for (int j=0; j<ys; j++) ::free(datap[j]);
    ::free(datap);

    state = JBXL_NORMAL;
    return state;
}



/////////////////////////////////////////////////////////////////////////////////////////

/**
PNGImage  jbxl::readPNGFile(const char* fname)

PNGファイルを読み込んで，PNGImage Class へデータを格納する．

@param  fname  読み込むファイル名

@return PNGImage データ．state に情報が入る．

@retval JBXL_NORMAL                @b state: 正常終了
@retval JBXL_ERROR                 @b state: 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR    @b state: ファイルオープンエラー
@retval JBXL_GRAPH_HEADER_ERROR    @b state: 不正ファイル（PNGファイルでない？）
@retval JBXL_GRAPH_IVDARG_ERROR    @b state: ファイル名が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  @b state: サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_MEMORY_ERROR    @b state: メモリエラー
*/
PNGImage  jbxl::readPNGFile(const char* fname)
{
    PNGImage png;

    if (fname==NULL) {
        png.state = JBXL_GRAPH_IVDARG_ERROR;
        return png;
    }
    //
    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) {
        png.state = JBXL_GRAPH_OPFILE_ERROR;
        return png;
    }
    //
    png = readPNGData(fp);
    fclose(fp);

    return png;
}


/**
PNGImage  jbxl::readPNGFileLimit(const char* fname, const PNGCheckLimit* lim)

PNGファイルを資源の制限 lim 付きで読み込んで，PNGImage Class へデータを格納する（PNGImage::readData(fp, lim)）．
lim が NULL の場合は readPNGFile() と同じ．

@param  fname  読み込むファイル名
@param  lim    制限値．NULL の場合は libpng の既定の制限だけ．

@return PNGImage データ．state に情報が入る（readPNGFile() の値と，JBXL_GRAPH_IVDDATA_ERROR: lim の大きさの制限を超える）．
*/
PNGImage  jbxl::readPNGFileLimit(const char* fname, const PNGCheckLimit* lim)
{
    PNGImage png;

    if (fname==NULL) {
        png.state = JBXL_GRAPH_IVDARG_ERROR;
        return png;
    }
    //
    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) {
        png.state = JBXL_GRAPH_OPFILE_ERROR;
        return png;
    }
    //
    png = readPNGDataLimit(fp, lim);
    fclose(fp);

    return png;
}


/**
PNGImage  jbxl::readPNGDataLimit(FILE* fp, const PNGCheckLimit* lim)

PNGファイルを資源の制限 lim 付きで読み込んで，PNGImage Class へデータを格納する（PNGImage::readData(fp, lim)）．
lim が NULL の場合は readPNGData() と同じ．

@param  fp   PNG のファイル．この関数では閉じない
@param  lim  読み込みの制限値．NULL も可
@return 読み込んだ画像．要 free()．失敗した場合は state にエラー番号が入る
*/
PNGImage  jbxl::readPNGDataLimit(FILE* fp, const PNGCheckLimit* lim)
{
    PNGImage png;

    if (fp==NULL) {
        png.state = JBXL_GRAPH_OPFILE_ERROR;
        return png;
    }
    //
    png.readData(fp, lim);

    return png;
}


/**
PNGImage  jbxl::readPNGData(FILE* fp)

PNGファイルを読み込んで，PNGImage Class へデータを格納する．

@param  fp  読み込むファイルの記述子

@return PNGImage データ．state に情報が入る．

@retval JBXL_NORMAL                @b state: 正常終了
@retval JBXL_ERROR                 @b state: 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR    @b state: ファイルディスクリプタ― が NULL
@retval JBXL_GRAPH_HEADER_ERROR    @b state: 不正ファイル（PNGファイルでない？）
@retval JBXL_GRAPH_IVDCOLOR_ERROR  @b state: サポート外のチャンネル（カラー）数
@retval JBXL_GRAPH_MEMORY_ERROR    @b state: メモリエラー
*/
PNGImage  jbxl::readPNGData(FILE* fp)
{
    PNGImage png;

    if (fp==NULL) {
        png.state = JBXL_GRAPH_OPFILE_ERROR;
        return png;
    }
    //
    png.readData(fp);

    return png;
}


/**
int  jbxl::writePNGFile(const char* fname, PNGImage* png)

png の画像データを fnameに書き出す．

@param  fname  ファイル名
@param  png    保存する PNGデータへのポインタ

@retval 0                          正常終了
@retval JBXL_ERROR                 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルオープンエラー
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    png にデータが無い
@retval JBXL_GRAPH_IVDARG_ERROR    ファイル名が NULL
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数
*/
int  jbxl::writePNGFile(const char* fname, PNGImage* png)
{
    if (fname==NULL || png==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (png->state!=JBXL_NORMAL || png->gp==NULL) return JBXL_GRAPH_NODATA_ERROR;

    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) {
        return JBXL_GRAPH_OPFILE_ERROR;
    }
    int ret = writePNGData(fp, png);
    if (fclose(fp)!=0 && ret==0) ret = JBXL_FILE_WRITE_ERROR;

    return ret;
}


/**
int  jbxl::writePNGData(FILE* fp, PNGImage* png)

png の画像データを fpに書き出す．

@param  fp     ファイル記述子
@param  png    保存する PNGデータへのポインタ

@retval 0                          正常終了
@retval JBXL_ERROR                 初期化エラー
@retval JBXL_GRAPH_OPFILE_ERROR    ファイルディスクリプタ が NULL
@retval JBXL_GRAPH_MEMORY_ERROR    メモリエラー
@retval JBXL_GRAPH_NODATA_ERROR    png にデータが無い
@retval JBXL_GRAPH_IVDCOLOR_ERROR  サポート外のチャンネル（カラー）数
*/
int  jbxl::writePNGData(FILE* fp, PNGImage* png)
{
    if (fp==NULL) return JBXL_GRAPH_OPFILE_ERROR;
    if (png==NULL) return JBXL_GRAPH_IVDARG_ERROR;
    if (png->state!=JBXL_NORMAL || png->gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    //
    int ret = png->writeData(fp);
    //
    if (ret==JBXL_NORMAL) ret = 0;
    else if (ret==0) ret = JBXL_ERROR;            // 情報なし？
    return ret;
}


#endif      // ENABLE_PNG


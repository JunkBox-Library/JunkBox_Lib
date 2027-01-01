/**
@brief    STL ファイル (アスキー形式，バイナリ形式) の読み込みと書き出し
@file     STL.cpp
@author   Fumi.Iseki (C)

STL の三角形を STLData の配列に読み込む処理と，STLData の配列または BREP の Contour のリストを書き出す処理を行う．
色などの拡張情報は扱わない．

@note バイナリ STL はリトルエンディアンで読み書きする．
*/

#include "STL.h"
#include "tools++.h"

#include <cfloat>
#include <cmath>
#include <limits>
#include <stdint.h>

using namespace jbxl;

static const size_t stlHeaderSize = 84;
static const size_t stlFacetSize = 50;

static uint32_t readLittleUint32(const unsigned char* bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1]<<8) |
           ((uint32_t)bytes[2]<<16) | ((uint32_t)bytes[3]<<24);
}


static bool readBinarySTLCount(FILE* fp, uint32_t& count)
{
    unsigned char header[stlHeaderSize];
    if (fread(header, 1, sizeof(header), fp)!=sizeof(header)) return false;
    count = readLittleUint32(header+80);

#ifdef WIN32
    struct _stat64 st;
    if (_fstat64(_fileno(fp), &st)!=0 || st.st_size<0) return false;
#else
    struct stat st;
    if (fstat(fileno(fp), &st)!=0 || st.st_size<0) return false;
#endif
    return (uint64_t)st.st_size==stlHeaderSize+(uint64_t)count*stlFacetSize;
}


/// 行頭の単語を照合し，一致したときだけ読み取り位置を進める．
static bool takeSTLWord(const char*& text, const char* word)
{
    const char* start = text;
    while (isspace((unsigned char)*start)) start++;
    size_t length = strlen(word);
    if (strncasecmp(start, word, length)!=0) return false;
    if (start[length]!='\0' && !isspace((unsigned char)start[length])) return false;
    text = start+length;
    return true;
}


static bool readSTLVector(const char* text, float* vector)
{
    for (int i=0; i<3; i++) {
        char* end;
        float value = strtof_c(text, &end);
        if (end==text || !std::isfinite(value) ||
            (*end!='\0' && !isspace((unsigned char)*end))) return false;
        vector[i] = value;
        text = end;
    }
    while (isspace((unsigned char)*text)) text++;
    return *text=='\0';
}


static STLData* readAsciiSTL(FILE* fp, long int* fno)
{
    STLData* data = NULL;
    size_t count = 0;
    size_t capacity = 0;
    const size_t maxCount = Min(SIZE_MAX/sizeof(STLData), (uint64_t)LONG_MAX);
    int vertices = -1;
    bool ended = false;         // 最後の facet の後に endsolid がある (途中までのファイルを検出する)
    char line[LBUF];

    char* readLine;
    while ((readLine = fgets(line, sizeof(line), fp))!=NULL) {
        const char* text = line;
        if (strchr(line, '\n')==NULL && !feof(fp)) break;

        if (takeSTLWord(text, "facet")) {
            if (vertices>=0 || !takeSTLWord(text, "normal")) break;     // 前の facet に endfacet が無い
            ended = false;
            STLData facet = {};
            if (!readSTLVector(text, facet.vect) || count==maxCount) break;

            if (count==capacity) {
                size_t next = capacity==0 ? Min((size_t)16, maxCount)
                                           : capacity+Min(capacity, maxCount-capacity);
                STLData* resized = (STLData*)realloc(data, next*sizeof(*data));
                if (resized==NULL) break;
                data = resized;
                capacity = next;
            }
            data[count++] = facet;
            vertices = 0;
        }
        else if (takeSTLWord(text, "vertex")) {
            if (vertices<0 || vertices>=3 ||
                !readSTLVector(text, data[count-1].vect+3+vertices*3)) break;
            vertices++;
        }
        else if (takeSTLWord(text, "endfacet")) {
            if (vertices!=3) break;
            vertices = -1;
        }
        else if (takeSTLWord(text, "endsolid")) {
            if (vertices>=0) break;     // facet の途中
            ended = true;
        }
        else if (takeSTLWord(text, "solid")) {
            if (vertices>=0) break;     // facet の途中
            ended = false;              // 次の solid が始まった．この solid の endsolid が必要
        }
    }

    // 全ての facet が endfacet で閉じられ，最後に endsolid があること
    if (readLine==NULL && feof(fp) && !ferror(fp) && count>0 && vertices==-1 && ended) {
        *fno = (long int)count;
        return data;
    }
    free(data);
    return NULL;
}


static STLData* readBinarySTL(FILE* fp, uint32_t count, long int* fno)
{
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,
                  "Binary STL requires IEEE 754 binary32 floats");
    const uint64_t maxCount = Min(SIZE_MAX/sizeof(STLData), (uint64_t)LONG_MAX);
    if (count>maxCount) return NULL;

    STLData* data = (STLData*)calloc(count==0 ? 1 : count, sizeof(*data));
    if (data==NULL) return NULL;

    for (uint32_t i=0; i<count; i++) {
        unsigned char facet[stlFacetSize];
        if (fread(facet, 1, sizeof(facet), fp)!=sizeof(facet)) {
            free(data);
            return NULL;
        }
        for (int j=0; j<12; j++) {
            uint32_t bits = readLittleUint32(facet+4*j);
            memcpy(&data[i].vect[j], &bits, sizeof(bits));
        }
    }
    *fno = (long int)count;
    return data;
}


/**
STLData*  jbxl::readSTLFile(char* fname, long int* fno)

STLファイルを読み込む．バイナリのファイル長が面数と一致するかどうかで形式を判別する．
成功時に面数を fno に設定する．エラー時は NULL を返し，fno を 0 にする．@n
アスキー形式では，全ての facet が endfacet で閉じられ，最後の solid が endsolid で閉じられていることを確認する (途中までのファイルはエラー)．

@param      fname  ファイル名
@param[out] fno    面の数の格納先．NULL は不可
@return 面の配列．要 freeSTL()
*/
DllExport STLData*  jbxl::readSTLFile(char* fname, long int* fno)
{
    if (fno==NULL) return NULL;
    *fno = 0;
    FILE* fp = fname==NULL ? NULL : fopen(fname, "rb");
    if (fp==NULL) return NULL;

    uint32_t count;
    STLData* data = NULL;
    if (readBinarySTLCount(fp, count)) data = readBinarySTL(fp, count, fno);
    else if (fseek(fp, 0, SEEK_SET)==0) data = readAsciiSTL(fp, fno);
    fclose(fp);
    return data;
}


/**
int  jbxl::writeSTLFile (char* fname, BREP_SOLID* solid, bool ascii)

STLファイルを書き込むラッパー関数．

アスキー，バイナリを指定する．デフォルトはバイナリ(ascii==false)．
書き込んだファセットの数を返す．

@param  fname  ファイル名
@param  solid  書き出すソリッド
@param  ascii  true: アスキー形式，false: バイナリ形式
@return 書き込んだ面の数．失敗した場合は負の値（writeSTLFileA()，writeSTLFileB() のエラー番号）
*/
DllExport int  jbxl::writeSTLFile (char* fname, BREP_SOLID* solid, bool ascii)
{
    int nn;

    if (ascii) nn = writeSTLFileA(fname, solid);
    else       nn = writeSTLFileB(fname, solid);

    if (nn<0) DEBUG_MODE PRINT_MESG("writeSTLFile: 書き込みに失敗．\n");
    return nn;
}


/**
DllExport int  jbxl::writeSTLFile (char* fname, BREP_SOLID_LIST solid_list, bool ascii)

STLファイルを書き込むラッパー関数．

アスキー，バイナリを指定する．デフォルトはバイナリ(ascii==false)．
書き込んだファセットの数を返す．

@param  fname       ファイル名
@param  solid_list  書き出すソリッドのリスト
@param  ascii       true: アスキー形式，false: バイナリ形式
@return 書き込んだ面の数．失敗した場合は負の値（writeSTLFileA()，writeSTLFileB() のエラー番号）
*/
DllExport int  jbxl::writeSTLFile (char* fname, BREP_SOLID_LIST solid_list, bool ascii)
{
    int nn;

    if (ascii) nn = writeSTLFileA(fname, solid_list);
    else       nn = writeSTLFileB(fname, solid_list);

    if (nn<0) DEBUG_MODE PRINT_MESG("writeSTLFile: 書き込みに失敗．\n");
    return nn;
}


/**
STLData*  jbxl::readSTLFileA(char* fname, long int* fno)

アスキー形式の STL を読み込む．各面の法線と3頂点の座標を検証する．

@param      fname  ファイル名
@param[out] fno    面の数の格納先．NULL は不可
@return 面の配列．要 freeSTL()．失敗した場合は NULL（fno は 0 になる）
*/
DllExport STLData*  jbxl::readSTLFileA(char* fname, long int* fno)
{
    if (fno==NULL) return NULL;
    *fno = 0;
    FILE* fp = fname==NULL ? NULL : fopen(fname, "r");
    if (fp==NULL) return NULL;

    STLData* data = readAsciiSTL(fp, fno);
    fclose(fp);
    return data;
}


/**
STLData*  jbxl::readSTLFileB(char* fname, long int* fno)

バイナリ形式の STL を読み込む．ヘッダの面数とファイル長が一致する場合に限り確保する．

@param      fname  ファイル名
@param[out] fno    面の数の格納先．NULL は不可
@return 面の配列．要 freeSTL()．失敗した場合は NULL（fno は 0 になる）
*/
DllExport STLData*  jbxl::readSTLFileB(char* fname, long int* fno)
{
    if (fno==NULL) return NULL;
    *fno = 0;
    FILE* fp = fname==NULL ? NULL : fopen(fname, "rb");
    if (fp==NULL) return NULL;

    uint32_t count;
    STLData* data = readBinarySTLCount(fp, count) ? readBinarySTL(fp, count, fno) : NULL;
    fclose(fp);
    return data;
}


/// ASCII STL の1つのソリッドの面を書き込む．nn に書いた面の数を加える．
/// 正常なら 0．面の数が int の範囲を超える場合と，法線か頂点に有限でない値 (NaN，Inf) がある場合は JBXL_ERROR (有限の double はそのまま書く)
static int  writeAsciiSTLFacets(FILE* fp, BREP_SOLID* solid, int& nn)
{
    BREP_CONTOUR_LIST::iterator icon;
    for (icon=solid->contours.begin(); icon!=solid->contours.end(); icon++){
        if (nn==INT_MAX) return JBXL_ERROR;
        const Vector<double>& nv = (*icon)->normal;
        bool finite = std::isfinite(nv.x) && std::isfinite(nv.y) && std::isfinite(nv.z);
        BREP_WING* cw = (*icon)->wing;
        for (int i=0; i<3 && finite; i++) {
            const Vector<double>& pt = cw->vertex->point;
            finite = std::isfinite(pt.x) && std::isfinite(pt.y) && std::isfinite(pt.z);
            cw = cw->next;
        }
        if (!finite) {
            PRINT_MESG("JBXL::writeSTLFileA: ERROR: value is not finite.\n");
            return JBXL_ERROR;
        }
        // 数値は有効桁数 9 (snprint_real()．小数点はロケールに依らず '.') で書く．以前は "%g" (有効桁数 6) だったので，
        // 座標が大きいと精度が失われていた (例: 81.441177 が 81.4412)．STL の数値は指数表記も書ける
        char n1[LEN_REAL*2], n2[LEN_REAL*2], n3[LEN_REAL*2];
        if (snprint_real(n1, LEN_REAL*2, nv.x, 9)<0 || snprint_real(n2, LEN_REAL*2, nv.y, 9)<0 || snprint_real(n3, LEN_REAL*2, nv.z, 9)<0) return JBXL_ERROR;
        fprintf(fp, "facet normal %s %s %s\n", n1, n2, n3);
        fprintf(fp, "    outer loop\n");

        BREP_WING* wing = (*icon)->wing;
        for (int i=0; i<3; i++) {
            Vector<double> vect = wing->vertex->point;
            if (snprint_real(n1, LEN_REAL*2, vect.x, 9)<0 || snprint_real(n2, LEN_REAL*2, vect.y, 9)<0 || snprint_real(n3, LEN_REAL*2, vect.z, 9)<0) return JBXL_ERROR;
            fprintf(fp, "        vertex %s %s %s\n", n1, n2, n3);
            wing = wing->next;
        }
        fprintf(fp,"    endloop\n");
        fprintf(fp,"endfacet\n");
        nn++;
    }
    return 0;
}


/**
int  jbxl::writeSTLFileA(char* fname, BREP_SOLID* solid)

BREP_SOLID のデータをアスキー形式の STLファイルとして書き込む．
ファイルは SafeOutputFile で作成し，書き込み，フラッシュ，クローズがすべて成功した場合だけ確定する（既存のファイルは
置き換えるまで変更しない．失敗した場合は自分で作った不完全なファイルを削除する）．

@param  fname  ファイル名
@param  solid  書き出すソリッド
@return 書き込んだ面の数．
@retval JBXL_ARGS_ERROR        引数（リストの中のソリッドを含む）が NULL
@retval JBXL_FILE_OPEN_ERROR   ファイルを開けない
@retval JBXL_FILE_WRITE_ERROR  書き込み・クローズ・確定に失敗した
@retval JBXL_ERROR             法線か頂点に有限でない値 (NaN，Inf) がある，又は面の数が int の範囲を超える
*/
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID* solid)
{
    if (fname==NULL || solid==NULL) return JBXL_ARGS_ERROR;

    SafeOutputFile out;
    FILE* fp = out.open(fname, true);
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid file open Error! (%s)\n", fname);
        return JBXL_FILE_OPEN_ERROR;
    }

    int  nn = 0;
    fprintf(fp, "solid %s\n", fname);
    int ret = writeAsciiSTLFacets(fp, solid, nn);
    fprintf(fp, "endsolid %s\n", fname);

    // 書き込みの失敗 (fprintf はエラー指示子を設定する)，フラッシュとクローズの失敗，確定の失敗を確認する
    if (!out.close() && ret==0) ret = JBXL_FILE_WRITE_ERROR;
    if (ret==0 && !out.commit()) ret = JBXL_FILE_WRITE_ERROR;
    if (ret!=0) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid file write Error! (%s)\n", fname);
        return ret;
    }
    return nn;
}


static void writeLittleUint32(unsigned char* bytes, uint32_t value)
{
    for (int i=0; i<4; i++) bytes[i] = (unsigned char)(value>>(8*i));
}


static bool writeBinarySTLHeader(FILE* fp, uint32_t count)
{
    unsigned char header[stlHeaderSize] = "STL Binary Data Program  by Fumi.Iseki";
    writeLittleUint32(header+80, count);
    return fwrite(header, 1, sizeof(header), fp)==sizeof(header);
}


/// 書き込める値か．NaN と Inf は正常なメッシュとして扱えないので書き込まない．有限で FLT_MAX を超える値の float への
/// キャストは未定義動作になるので書き込まない
static bool isSTLFloat(double v)
{
    return std::isfinite(v) && fabs(v)<=(double)FLT_MAX;
}


/// 正常なら 0．書き込めない値がある場合は JBXL_ERROR，書き込みの失敗は JBXL_FILE_WRITE_ERROR
static int  writeBinarySTLFacets(FILE* fp, BREP_SOLID* solid)
{
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,
                  "Binary STL requires IEEE 754 binary32 floats");
    for (BREP_CONTOUR* contour : solid->contours) {
        double dvals[12];
        dvals[0] = contour->normal.x;
        dvals[1] = contour->normal.y;
        dvals[2] = contour->normal.z;

        BREP_WING* wing = contour->wing;
        for (int i=0; i<3; i++) {
            const Vector<double>& point = wing->vertex->point;
            dvals[3*i+3] = point.x;
            dvals[3*i+4] = point.y;
            dvals[3*i+5] = point.z;
            wing = wing->next;
        }

        unsigned char facet[stlFacetSize] = {};
        for (int i=0; i<12; i++) {
            if (!isSTLFloat(dvals[i])) {
                PRINT_MESG("JBXL::writeSTLFileB: ERROR: value is not finite or out of float range.\n");
                return JBXL_ERROR;
            }
            float value = (float)dvals[i];
            uint32_t bits;
            memcpy(&bits, &value, sizeof(bits));
            writeLittleUint32(facet+4*i, bits);
        }
        if (fwrite(facet, 1, sizeof(facet), fp)!=sizeof(facet)) return JBXL_FILE_WRITE_ERROR;
    }
    return 0;
}


static const uint64_t stlWriteMaxCount = Min((uint64_t)INT_MAX, (uint64_t)UINT32_MAX);


/**
int  jbxl::writeSTLFileB(char* fname, BREP_SOLID* solid)

BREP_SOLID のデータをバイナリ形式の STLファイルとして書き込む．ファイルの作成と確定は writeSTLFileA() と同じ．

@param  fname  ファイル名
@param  solid  書き出すソリッド

@return 書き込んだ面の数．
@retval JBXL_ARGS_ERROR        引数（リストの中のソリッドを含む）が NULL
@retval JBXL_FILE_OPEN_ERROR   ファイルを開けない
@retval JBXL_FILE_WRITE_ERROR  書き込み・クローズ・確定に失敗した
@retval JBXL_ERROR             法線か頂点に有限でない値 (NaN，Inf) 又は float の範囲を超える値がある，又は面の数が int の範囲を超える
*/
DllExport int  jbxl::writeSTLFileB(char* fname, BREP_SOLID* solid)
{
    if (fname==NULL || solid==NULL) return JBXL_ARGS_ERROR;
    size_t count = solid->contours.size();
    if (count>stlWriteMaxCount) {
        PRINT_MESG("JBXL::writeSTLFileB: ERROR: too many facets. (%s)\n", fname);
        return JBXL_ERROR;
    }

    SafeOutputFile out;
    FILE* fp = out.open(fname);
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileB: ERROR: Solid file open Error! (%s)\n", fname);
        return JBXL_FILE_OPEN_ERROR;
    }

    int ret = writeBinarySTLHeader(fp, (uint32_t)count) ? 0 : JBXL_FILE_WRITE_ERROR;
    if (ret==0) ret = writeBinarySTLFacets(fp, solid);
    if (!out.close() && ret==0) ret = JBXL_FILE_WRITE_ERROR;
    if (ret==0 && !out.commit()) ret = JBXL_FILE_WRITE_ERROR;
    if (ret!=0) {
        PRINT_MESG("JBXL::writeSTLFileB: ERROR: Solid file write Error! (%s)\n", fname);
        return ret;
    }
    return (int)count;
}


/**
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID_LIST solid_list)

全ソリッドを1つのアスキー形式の STLファイルとして書き込む．ファイルの作成と確定は writeSTLFileA(char*, BREP_SOLID*) と同じ．

@param  fname       ファイル名
@param  solid_list  書き出すソリッドのリスト
@return 書き込んだ面の数．
@retval JBXL_ARGS_ERROR        引数（リストの中のソリッドを含む）が NULL
@retval JBXL_FILE_OPEN_ERROR   ファイルを開けない
@retval JBXL_FILE_WRITE_ERROR  書き込み・クローズ・確定に失敗した
@retval JBXL_ERROR             法線か頂点に有限でない値 (NaN，Inf) がある，又は面の数が int の範囲を超える
*/
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID_LIST solid_list)
{
    if (fname==NULL) return JBXL_ARGS_ERROR;
    for (BREP_SOLID* solid : solid_list) if (solid==NULL) return JBXL_ARGS_ERROR;

    SafeOutputFile out;
    FILE* fp = out.open(fname, true);
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid list file open Error! (%s)\n", fname);
        return JBXL_FILE_OPEN_ERROR;
    }

    int  nn = 0;
    int  ret = 0;
    fprintf(fp, "solid %s\n", fname);
    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end() && ret==0; isolid++){
        ret = writeAsciiSTLFacets(fp, *isolid, nn);
    }
    fprintf(fp, "endsolid %s\n", fname);

    if (!out.close() && ret==0) ret = JBXL_FILE_WRITE_ERROR;
    if (ret==0 && !out.commit()) ret = JBXL_FILE_WRITE_ERROR;
    if (ret!=0) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid list file write Error! (%s)\n", fname);
        return ret;
    }
    return nn;
}


/**
int  jbxl::writeSTLFileB(char* fname, BREP_SOLID_LIST solid_list)

全ソリッドを1つのバイナリ STLファイルとして書き込む．ファイルの作成と確定は writeSTLFileA() と同じ．

@param  fname       ファイル名
@param  solid_list  書き出すソリッドのリスト

@return 書き込んだ面の数．
@retval JBXL_ARGS_ERROR        引数（リストの中のソリッドを含む）が NULL
@retval JBXL_FILE_OPEN_ERROR   ファイルを開けない
@retval JBXL_FILE_WRITE_ERROR  書き込み・クローズ・確定に失敗した
@retval JBXL_ERROR             法線か頂点に有限でない値 (NaN，Inf) 又は float の範囲を超える値がある，又は面の数が int の範囲を超える
*/
DllExport int  jbxl::writeSTLFileB(char* fname, BREP_SOLID_LIST solid_list)
{
    if (fname==NULL) return JBXL_ARGS_ERROR;
    uint64_t count = 0;
    for (BREP_SOLID* solid : solid_list) {
        if (solid==NULL) return JBXL_ARGS_ERROR;
        if (solid->contours.size()>stlWriteMaxCount-count) {
            PRINT_MESG("JBXL::writeSTLFileB: ERROR: too many facets. (%s)\n", fname);
            return JBXL_ERROR;
        }
        count += solid->contours.size();
    }

    SafeOutputFile out;
    FILE* fp = out.open(fname);
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileB: ERROR: Solid list file open Error! (%s)\n", fname);
        return JBXL_FILE_OPEN_ERROR;
    }

    int ret = writeBinarySTLHeader(fp, (uint32_t)count) ? 0 : JBXL_FILE_WRITE_ERROR;
    for (BREP_SOLID* solid : solid_list) {
        if (ret!=0) break;
        ret = writeBinarySTLFacets(fp, solid);
    }
    if (!out.close() && ret==0) ret = JBXL_FILE_WRITE_ERROR;
    if (ret==0 && !out.commit()) ret = JBXL_FILE_WRITE_ERROR;
    if (ret!=0) {
        PRINT_MESG("JBXL::writeSTLFileB: ERROR: Solid list file write Error! (%s)\n", fname);
        return ret;
    }
    return (int)count;
}


/**
void  jbxl::println_FacetAsciiSTL(BREP_CONTOUR* contour)

contourの情報を STLのアスキー形式で表示する
readSTLFileA()で読み込み可

@param  contour  表示する面．NULL は不可
*/
DllExport void  jbxl::println_FacetAsciiSTL(BREP_CONTOUR* contour)
{
    BREP_WING* wing = contour->wing;

    PRINT_MESG("facet normal %g %g %g\n", contour->normal.x, contour->normal.y, contour->normal.z);
    PRINT_MESG("outer loop\n");
    for (int i=0; i<3; i++) {
        Vector<double> vect = wing->vertex->point;
        PRINT_MESG("vertex %g %g %g\n", vect.x, vect.y, vect.z);
        wing = wing->next;
    }
    PRINT_MESG("endloop\n");
    PRINT_MESG("endfacet\n");
}


/**
readSTLFile() などで読み込んだ面の配列を解放する．

@param  stldata  解放する配列．NULL なら何もしない
*/
DllExport void  jbxl::freeSTL(STLData* stldata)
{
    if (stldata!=NULL) free(stldata);
}

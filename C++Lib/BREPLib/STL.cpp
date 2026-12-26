/**
@brief    STL ファイル入出力用ライブラリ
@file     STL.cpp
@author   Fumi.Iseki (C)

@note バイナリ STL はリトルエンディアンで読み書きする．
*/

#include "STL.h"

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


// 行頭の単語を照合し，一致したときだけ読み取り位置を進める．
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
        float value = strtof(text, &end);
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


/**
int  jbxl::writeSTLFileA(char* fname, BREP_SOLID* solid)

BREP_SOLID のデータをアスキー形式の STLファイルとして書き込む
@return 書き込んだ面の数．
@retval -1 ファイルを開けない，または書き込み・クローズに失敗した (ファイルは途中まで書かれている場合がある)．
*/
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID* solid)
{
    FILE* fp;
    int   nn = 0;

    fp = fopen(fname, "w");
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid file open Error! (%s)\n", fname);
        return -1;
    }

    fprintf(fp, "solid %s\n", fname);

    BREP_CONTOUR_LIST::iterator icon;
    for (icon=solid->contours.begin(); icon!=solid->contours.end(); icon++){
        fprintf(fp, "facet normal %g %g %g\n", (*icon)->normal.x, (*icon)->normal.y, (*icon)->normal.z);
        fprintf(fp, "    outer loop\n");

        BREP_WING* wing = (*icon)->wing;
        for (int i=0; i<3; i++) {
            Vector<double> vect = wing->vertex->point;
            fprintf(fp, "        vertex %g %g %g\n", vect.x, vect.y, vect.z);
            wing = wing->next;
        }
        fprintf(fp,"    endloop\n");
        fprintf(fp,"endfacet\n");
        nn++;
    }
    fprintf(fp, "endsolid %s\n", fname);

    // 書き込みの失敗 (fprintf はエラー指示子を設定する) とクローズの失敗を確認する
    bool ok = !ferror(fp);
    if (fclose(fp)!=0) ok = false;
    if (!ok) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid file write Error! (%s)\n", fname);
        return -1;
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


static bool writeBinarySTLFacets(FILE* fp, BREP_SOLID* solid)
{
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,
                  "Binary STL requires IEEE 754 binary32 floats");
    for (BREP_CONTOUR* contour : solid->contours) {
        float values[12];
        values[0] = (float)contour->normal.x;
        values[1] = (float)contour->normal.y;
        values[2] = (float)contour->normal.z;

        BREP_WING* wing = contour->wing;
        for (int i=0; i<3; i++) {
            const Vector<double>& point = wing->vertex->point;
            values[3*i+3] = (float)point.x;
            values[3*i+4] = (float)point.y;
            values[3*i+5] = (float)point.z;
            wing = wing->next;
        }

        unsigned char facet[stlFacetSize] = {};
        for (int i=0; i<12; i++) {
            uint32_t bits;
            memcpy(&bits, &values[i], sizeof(bits));
            writeLittleUint32(facet+4*i, bits);
        }
        if (fwrite(facet, 1, sizeof(facet), fp)!=sizeof(facet)) return false;
    }
    return true;
}


static const uint64_t stlWriteMaxCount = Min((uint64_t)INT_MAX, (uint64_t)UINT32_MAX);


/**
int  jbxl::writeSTLFileB(char* fname, BREP_SOLID* solid)

BREP_SOLID のデータをバイナリ形式の STLファイルとして書き込む．
成功時は面数，入出力エラーまたは表現範囲を超える面数の場合は -1 を返す．
*/
DllExport int  jbxl::writeSTLFileB(char* fname, BREP_SOLID* solid)
{
    size_t count = solid->contours.size();
    if (count>stlWriteMaxCount) return -1;

    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) return -1;

    bool ok = writeBinarySTLHeader(fp, (uint32_t)count) && writeBinarySTLFacets(fp, solid);
    if (fclose(fp)!=0) ok = false;
    return ok ? (int)count : -1;
}


/**
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID_LIST solid_list)

BREP_SOLID のデータをアスキー形式の STLファイルとして書き込む
@return 書き込んだ面の数．
@retval -1 ファイルを開けない，または書き込み・クローズに失敗した (ファイルは途中まで書かれている場合がある)．
*/
DllExport int  jbxl::writeSTLFileA(char* fname, BREP_SOLID_LIST solid_list)
{
    FILE* fp;
    int   nn = 0;

    fp = fopen(fname, "w");
    if (fp==NULL) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid list file open Error! (%s)\n", fname);
        return -1;
    }

    fprintf(fp, "solid %s\n", fname);

    BREP_SOLID_LIST::iterator isolid;
    for (isolid=solid_list.begin(); isolid!=solid_list.end(); isolid++){
        //
        BREP_CONTOUR_LIST::iterator icon;
        for (icon=(*isolid)->contours.begin(); icon!=(*isolid)->contours.end(); icon++){
            fprintf(fp, "facet normal %g %g %g\n", (*icon)->normal.x, (*icon)->normal.y, (*icon)->normal.z);
            fprintf(fp, "    outer loop\n");

            BREP_WING* wing = (*icon)->wing;
            for (int i=0; i<3; i++) {
                Vector<double> vect = wing->vertex->point;
                fprintf(fp, "        vertex %g %g %g\n", vect.x, vect.y, vect.z);
                wing = wing->next;
            }
            fprintf(fp,"    endloop\n");
            fprintf(fp,"endfacet\n");
            nn++;
        }
    }
    fprintf(fp, "endsolid %s\n", fname);

    // 書き込みの失敗 (fprintf はエラー指示子を設定する) とクローズの失敗を確認する
    bool ok = !ferror(fp);
    if (fclose(fp)!=0) ok = false;
    if (!ok) {
        PRINT_MESG("JBXL::writeSTLFileA: ERROR: Solid list file write Error! (%s)\n", fname);
        return -1;
    }
    return nn;
}


/**
int  jbxl::writeSTLFileB(char* fname, BREP_SOLID_LIST solid_list)

全ソリッドを1つのバイナリ STLファイルとして書き込む．
成功時は面数，入出力エラーまたは表現範囲を超える面数の場合は -1 を返す．
*/
DllExport int  jbxl::writeSTLFileB(char* fname, BREP_SOLID_LIST solid_list)
{
    uint64_t count = 0;
    for (BREP_SOLID* solid : solid_list) {
        if (solid->contours.size()>stlWriteMaxCount-count) return -1;
        count += solid->contours.size();
    }

    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) return -1;

    bool ok = writeBinarySTLHeader(fp, (uint32_t)count);
    for (BREP_SOLID* solid : solid_list) {
        if (!ok) break;
        ok = writeBinarySTLFacets(fp, solid);
    }
    if (fclose(fp)!=0) ok = false;
    return ok ? (int)count : -1;
}


/**
void  jbxl::println_FacetAsciiSTL(BREP_CONTOUR* contour)

contourの情報を STLのアスキー形式で表示する
readSTLFileA()で読み込み可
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


DllExport void  jbxl::freeSTL(STLData* stldata)
{
    if (stldata!=NULL) free(stldata);
}

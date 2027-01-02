/**
@brief   文字列処理，数値と文字列の変換，バイト順の変換，ファイル・ディレクトリ操作，符号化，乱数，時刻などの汎用関数
@file
@author  Fumi.Iseki (C)
@date    2005/10/10

Base64，Quoted-Printable，URL エンコードの変換，漢字コードの変換，UUID の変換，リングバッファ，シグナル処理なども含む．
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include "tools.h"
#include "jbxl_state.h"
#include <limits.h>
#include <fcntl.h>
#include <errno.h>
#include <math.h>
#include <float.h>
#include <locale.h>

#ifdef WIN32
    #include <bcrypt.h>
    #pragma comment(lib, "bcrypt.lib")
#endif


int   DebugMode     = OFF;
int   UnitTestMode  = OFF;

int   KanjiCode     = CODE_UTF8;                    ///< システムの漢字コード
int   HostEndian    = UNKNOWN_ENDIAN;               ///< システムの Endian

unsigned long int UsedMemoryBase = 0;               ///< メモリチェック用

//
unsigned char  LocalIPNum[4]   = {0x7f, 0x00, 0x00, 0x01};    ///< 127.0.0.1 のバイナリ
unsigned char  LocalIPNum6[16] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01}; ///< ::1 のバイナリ


///////////////////////////////////////////////////////////////////////////////////////////
// 

// case of C++, isNull() is inline

#ifndef CPLUSPLUS

/**
int  isNull(void* p)

ポインタが NULLかどうかを検査する．@n
Windowsの場合，無効ポインタも検出する．

@param  p     検査するポインタ．

@retval TRUE  ポインタがNULL，または無効（Windowsの場合）
@retval FALSE ポインタはNULLではなく有効（Windowsの場合）である．

@attention
JunkBox_LIb++ の場合はこの関数ではなく，inline型の isNull() が使用される．
*/
int  isNull(void* p)
{
    if (p==NULL) return TRUE;

#ifdef WIN32
    if (p==WIN_DD_NULL) return TRUE;
#endif

    return FALSE;
}

#endif


///////////////////////////////////////////////////////////////////////////////////////////
// 

/**
int is_little_endian(void)

エンディアンの動的チェック

一度呼び出すと，大域変数 @b HostEndian に @b LITTLE_ENDIAN か @b BIG_ENDIAN が設定される．

@retval TRUE   Little Endian
@retval FALSE  Big Endian

@see HostEndian, is_big_endian()
*/
int is_little_endian(void)
{
    unsigned char x[] = {0x01, 0x00};

    if (HostEndian==LITTLE_ENDIAN) return TRUE;

    else if (HostEndian==BIG_ENDIAN) return FALSE;

    else {
        unsigned short* xx = (unsigned short*)x;
        if (*xx==1) {
            HostEndian = LITTLE_ENDIAN;
            return TRUE;
        }
        else {
            HostEndian = BIG_ENDIAN;
            return FALSE;
        }
    }
}


/**
int is_big_endian(void)

エンディアンの動的チェック

一度呼び出すと，大域変数 @b HostEndian に @b LITTLE_ENDIAN か @b BIG_ENDIAN が設定される．

@retval TRUE   Big Endian
@retval FALSE  Little Endian

@see HostEndian, is_little_endian()
*/
int is_big_endian(void)
{
    unsigned char x[] = {0x00, 0x01};

    if (HostEndian==BIG_ENDIAN) return TRUE;

    else if (HostEndian==LITTLE_ENDIAN) return FALSE;

    else {
        unsigned short* xx = (unsigned short*)x;
        if (*xx==1) {
            HostEndian = BIG_ENDIAN;
            return TRUE;
        }
        else {
            HostEndian = LITTLE_ENDIAN;
            return FALSE;
        }
    }
}


/**
void  check_endian(void)

大域変数 @b HostEndian に @b LITTLE_ENDIAN か @b BIG_ENDIAN を設定する．

@see HostEndian
*/
void  check_endian(void)
{
    if (HostEndian==UNKNOWN_ENDIAN) is_little_endian();
} 


/** double double_from_little_endian(void* ptr)

Little Endian形式で格納されている double型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した double型の値
*/
double double_from_little_endian(void* ptr)
{
    double ret = *((double*)ptr);
    
    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 8);
    return ret;
}


/**
float float_from_little_endian(void* ptr)

Little Endian形式で格納されている float型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した float型の値
*/
float float_from_little_endian(void* ptr)
{
    float ret = *((float*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
int  int_from_little_endian(void* ptr)

Little Endian形式で格納されている int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した int型の値
*/
int  int_from_little_endian(void* ptr)
{
    int ret = *((int*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
unsigned int  uint_from_little_endian(void* ptr)

Little Endian形式で格納されている unsigned int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した unsigned int型の値
*/
unsigned int  uint_from_little_endian(void* ptr)
{
    unsigned int ret = *((unsigned int*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
short short_from_little_endian(void* ptr)

Little Endian形式で格納されている short int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した short int型の値
*/
short short_from_little_endian(void* ptr)
{
    short ret = *((short*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 2);
    return ret;
}


/**
unsigned short ushort_from_little_endian(void* ptr)

Little Endian形式で格納されている unsigned short int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した unsigned short int型の値
*/
unsigned short ushort_from_little_endian(void* ptr)
{
    unsigned short ret = *((unsigned short*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==BIG_ENDIAN) reverse_str((uByte*)(&ret), 2);
    return ret;
}


/**
double double_from_big_endian(void* ptr)

Big Endian形式で格納されている double型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した double型の値
*/
double double_from_big_endian(void* ptr)
{
    double ret = *((double*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 8);
    return ret;
}


/**
float float_from_big_endian(void* ptr)

Big Endian形式で格納されている float型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した float型の値
*/
float float_from_big_endian(void* ptr)
{
    float ret = *((float*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
int  int_from_big_endian(void* ptr)

Big Endian形式で格納されている int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した int型の値
*/
int  int_from_big_endian(void* ptr)
{
    int ret = *((int*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
unsigned int  uint_from_big_endian(void* ptr)

Big Endian形式で格納されている unsigned int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した unsigned int型の値
*/
unsigned int  uint_from_big_endian(void* ptr)
{
    int ret = *((unsigned int*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 4);
    return ret;
}


/**
short short_from_big_endian(void* ptr)

Big Endian形式で格納されている short int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した short int型の値
*/
short short_from_big_endian(void* ptr)
{
    short ret = *((short*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 2);
    return ret;
}


/**
unsigned short ushort_from_big_endian(void* ptr)

Big Endian形式で格納されている unsigned short int型の値を取り出す．

@param  ptr  変数が格納されているメモリへのポインタ
@return 取り出した unsigned short int型の値
*/
unsigned short ushort_from_big_endian(void* ptr)
{
    unsigned short ret = *((unsigned short*)ptr);

    if (HostEndian==UNKNOWN_ENDIAN) check_endian();
    if (HostEndian==LITTLE_ENDIAN) reverse_str((uByte*)(&ret), 2);
    return ret;
}


///////////////////////////////////////////////////////////////////////////////////////////
// Time

//char  _Local_Time[64];      ///< 作業用（ローカルタイム）


/*
char*  get_localtime(char c1, char c2, char c3, char c4)

非推奨．use get_local_timestamp(time(0), "%Y/%m/%dT%H:%M:%SZ")

ローカルタイムを "年c1月c1日c2時c3分c3秒c4" の形式で返す．@n
返ってきた char* ポインタは free() してはいけない.

@return "年c1月c1日c2時c3分c3秒c4" 形式のローカルタイム

@code
    printf("%s\n", get_localtime('/', 'T', ':', 'Z'));

    2021/08/16T15:04:56Z
@endcode
*/
/*
char*  get_localtime(char c1, char c2, char c3, char c4)
{
    struct tm* pt;
    time_t tm;

    tm = time(NULL);
    pt = localtime(&tm);

    snprintf(_Local_Time, 63, "%04d%c%02d%c%02d%c%02d%c%02d%c%02d%c",
                pt->tm_year+1900, c1, pt->tm_mon+1, c1, pt->tm_mday, c2,
                pt->tm_hour, c3, pt->tm_min, c3, pt->tm_sec, c4);

    return _Local_Time;
}
*/


/*
char*  get_localtime_ts(char c1, char c2, char c3, char c4)

非推奨．use get_local_timestamp(time(0), "%Y/%m/%dT%H:%M:%SZ")

ローカルタイムを "年c1月c1日c2時c3分c3秒c4" の形式で返す．@n
返ってきた char* ポインタは free() すること．

@return "年c1月c1日c2時c3分c4秒c5" 形式のローカルタイム．要 free
*/
/*
char*  get_localtime_ts(char c1, char c2, char c3, char c4)
{
    struct tm* pt;
    time_t tm;
    char*  local_tm = NULL;

    local_tm = (char*)malloc(64);
    if (local_tm==NULL) return NULL;
    memset(local_tm, 0, 64);

    tm = time(NULL);
    pt = localtime(&tm);

    snprintf(local_tm, 63, "%04d%c%02d%c%02d%c%02d%c%02d%c%02d%c", 
                pt->tm_year+1900, c1, pt->tm_mon+1, c1, pt->tm_mday, c2, 
                pt->tm_hour, c3, pt->tm_min, c3, pt->tm_sec, c4);

    return local_tm;
}
*/


// 要 free
// char* ltime = get_local_timestamp(time(0), "%Y/%m/%dT%H:%M:%SZ")
//
/**
時刻を，地方時の文字列に変換する．

@param  date    変換する時刻
@param  format  strftime() の書式
@return 文字列（最大 62文字）．要 free()．format が NULL，変換できない，またはメモリ不足の場合は NULL
*/
char*  get_local_timestamp(time_t date, const char* format)
{
    if (format==NULL) return NULL;
    struct tm* tm = localtime(&date);
    if (tm==NULL) return NULL;

    char* buf = (char*)calloc(64, 1);
    if (buf==NULL) return NULL;
    strftime(buf, 63, format, tm);
    return buf;
}


// 要 free
/**
時刻を，協定世界時 (UTC) の文字列に変換する．

@param  date    変換する時刻
@param  format  strftime() の書式
@return 文字列（最大 62文字）．要 free()．format が NULL，変換できない，またはメモリ不足の場合は NULL
*/
char*  get_gmt_timestamp(time_t date, const char* format)
{
    if (format==NULL) return NULL;
    struct tm* tm = gmtime(&date);
    if (tm==NULL) return NULL;

    char* buf = (char*)calloc(64, 1);
    if (buf==NULL) return NULL;
    strftime(buf, 63, format, tm);
    return buf;
}


///////////////////////////////////////////////////////////////////////////////////////////

/**
char*  get_line(char* buf, int n)

文字型データstrのバッファ内の n行目を取り出す．改行コードは削除される．

取り出した行を char型変数のバッファに格納して返す．@n
バッファの最後が '@\0' で終わっている場合，バッファを越えて行を読もうとした場合は NULL を返す．@n
'@\0' で終わっていない場合，バッファが何処で終わりかを知る事は（簡単な方法では）できない．

返されたデータは free()する必要がある．

@param  buf  操作対象文の字列型データ(含む改行)
@param  n    行の指定．1 から数える．
@return      指定された n行目の文字列．改行は含まない．要 free
*/
char*  get_line(char* buf, int n)
{
    int   i, j, pos, cnt;
    char* ret = NULL;

    if (buf==NULL) return NULL;

    for(i=0,j=0; j<n-1; j++) {
        while (buf[i]!=CHAR_LF && buf[i]!=CHAR_CR && buf[i]!='\0') i++;
        while (buf[i]==CHAR_LF || buf[i]==CHAR_CR) i++;
    }
    if (buf[i]=='\0') return  NULL;

    pos = i;
    while (buf[i]!=CHAR_LF && buf[i]!=CHAR_CR && buf[i]!='\0') i++;
    cnt = i - pos;

    if (cnt>=0) {  
        ret = (char*)malloc(cnt+1);
        if (ret==NULL) return NULL;

        for(i=0; i<cnt; i++) ret[i] = buf[pos+i];
        ret[cnt] = '\0';
    }
    return  ret;
}


/**
char*  get_seq_data(char* buf, int* ptr)

文字型データ bufのバッファ内の行データをシーケンシャルに取り出す．

改行コードは削除される．連続して呼び出す場合，一番最初は *ptrに 0を設定し，以後は *ptrの内容は変えない．@n 
取り出した行を char型変数のバッファに格納して返す．@n
バッファの最後が '@\0' で終わっている場合，バッファを越えて行を読もうとした時は NULL を返す．@n
'@\0' で終わっていない場合，バッファが何処で終わりかを知る事は（簡単な方法では）できない．

返されたデータは free() する必要がある．

@param[in]   buf  操作対象文の字列型データ(含む改行)
@param[in,out]   ptr  読み込みを開始するデータの位置（バイト）． 
@n                次のデータが始まる位置（バイト）． 
@return      指定されたポインタ以下の一行分の文字列．改行は含まない．要 free
*/
char*  get_seq_data(char* buf, int* ptr)
{
    int   pos, cnt;
    char* ret = NULL;

    if (buf==NULL || buf[*ptr]=='\0') return NULL;

    pos = *ptr;
    while (buf[*ptr]!=CHAR_LF && buf[*ptr]!=CHAR_CR && buf[*ptr]!='\0') (*ptr)++;
    cnt = *ptr - pos;

    if (cnt>=0) {  
        ret = (char*)malloc(cnt+1);
        if (ret==NULL) return NULL;

        int i;
        for(i=0; i<cnt; i++) ret[i] = buf[pos+i];
        ret[cnt] = '\0';
    }

    while (buf[*ptr]==CHAR_LF || buf[*ptr]==CHAR_CR) (*ptr)++;
    return  ret;
}


/**
char*  awk(char* buf, char cc, int n)

ccを区切り記号として, strのバッファ内の n番目の項目を返す．
返されたデータは free()する必要がある．

@param  buf  操作対象文字列．
@param  cc   区切り文字．
@param  n    項目の指定． 1から数える．

@return 指定された n番目の項目の文字列．要 free
@see cawk()
*/
char*  awk(char* buf, char cc, int n)
{
    int i, j, pos, cnt;
    char*  item = NULL;

    if (buf==NULL) return NULL;

    for(i=0,j=0; j<n-1; j++) {
        while (buf[i]!='\0' && buf[i]!=cc) i++;
        if (buf[i]==cc) i++;
    }
    if (buf[i]=='\0')  return NULL;

    pos = i;
    while (buf[i]!='\0' && buf[i]!=cc) i++;
    cnt = i - pos;

    item = (char*)malloc(cnt+1);
    if (item==NULL) return NULL;

    for (i=0; i<cnt; i++) item[i] = buf[pos+i];
    item[cnt] = '\0';

    return item;
}


/**
char*  cawk(char* buf, char cc, int n)

ccを区切り記号として, strのバッファ内の n番目の項目を返す．

n は 1から数える．連続する cc(区切り)は一つの区切りとみなす．
返されたデータは free()する必要がある．

@param  buf  操作対象文字列．
@param  cc   区切り文字．
@param  n    項目の指定．

@return 指定された n番目の項目の文字列．要 free.
@see awk()
*/
char*  cawk(char* buf, char cc, int n)
{
    int i, j, pos, cnt;
    char*  item = NULL;

    if (buf==NULL) return NULL;

    for(i=0,j=0; j<n-1; j++) {
        while (buf[i]!='\0' && buf[i]!=cc) i++;
        while (buf[i]!='\0' && buf[i]==cc) i++;
    }
    if (buf[i]=='\0') return NULL;

    pos = i;
    while (buf[i]!='\0' && buf[i]!=cc) i++;
    cnt = i - pos;

    item = (char*)malloc(cnt+1);
    if (item==NULL) return NULL;

    for (i=0; i<cnt; i++) item[i] = buf[pos+i];
    item[cnt] = '\0';

    return item;
}


/**
int  bincmp(unsigned char* b1, unsigned char* b2, int n) 

バイナリデータ s1と s2 nバイト比較する．

@param  b1  比較するバイナリデータ1
@param  b2  比較するバイナリデータ2
@param  n   比較するバイト数

@retval 0   一致する
@retval 1   一致しない

@attention strncmp()の戻り値の定義とは若干異なるので注意すること．
*/
int  bincmp(unsigned char* b1, unsigned char* b2, int n) 
{
    int i;

    if (b1==NULL || b2==NULL) return 1;

    for (i=0; i<n; i++) {
        if (b1[i]!=b2[i]) return 1;
    }

    return 0;
}


/**
int  strnrvscmp(const char* s1, const char* s2, int n) 

文字列 s1と s2を後ろから n文字比較する．

@param  s1  比較する文字列．NULL の場合は 1 を返す
@param  s2  比較する文字列．NULL の場合は 1 を返す
@param  n   比較する文字数．どちらかの文字列が n より短い場合は一致しない
@retval 0  一致する
@retval 1  一致しない

@attention strncmp()の戻り値の定義とは若干異なるので注意すること．
*/
int  strnrvscmp(const char* s1, const char* s2, int n) 
{
    int j1, j2;
    
    if (s1==NULL || s2==NULL) return 1;

    j1 = (int)strlen(s1) - 1;
    j2 = (int)strlen(s2) - 1;

    while (n>0 && j1>=0 && j2>=0) {
        if (s1[j1--] != s2[j2--]) return 1;
        n--;
    }

    if (n==0) return 0;
    else      return 1;
}


/**
int  strncaservscmp(const char* s1, const char* s2, int n) 

文字列 s1と s2を後ろから n文字比較する．

大文字小文字は区別しない．
@param  s1  比較する文字列．NULL の場合は 1 を返す
@param  s2  比較する文字列．NULL の場合は 1 を返す
@param  n   比較する文字数．どちらかの文字列が n より短い場合は一致しない
@retval 0  一致する
@retval 1  一致しない

@attention strncmp()の戻り値の定義とは若干異なるので注意すること．
*/
int  strncaservscmp(const char* s1, const char* s2, int n) 
{
    int j1, j2;
    
    if (s1==NULL || s2==NULL) return 1;

    j1 = (int)strlen(s1) - 1;
    j2 = (int)strlen(s2) - 1;

    while (n>0 && j1>=0 && j2>=0) {
        if (toupper(s1[j1--]) != toupper(s2[j2--])) return 1;
        n--;
    }

    if (n==0) return 0;
    else      return 1;
}


/**
char*  strstrcase(const char* buf, const char* nd)

文字列 bufの中に部分文字列 ndがあるかどうかをチェックする．大文字小文字を区別しない．    

大文字小文字を区別しない点を除けば，strstr() と同じ．@n
つまり strcasestr() と同じ．標準で strcasestr()が存在しない場合に使用．

@param  buf  検索対象の文字列
@param  nd   検索する部分文字列
@return 部分文字列の開始を指すポインタ．部分文字列が見つからない場合は NULL

@see strstr(), strcasestr()
*/
char*  strstrcase(const char* buf, const char* nd)
{
    char* pp;
    char* pb;
    char* pn;

    if (buf==NULL || nd==NULL) return NULL;

    pb = (char*)malloc(strlen(buf)+1);
    if (pb==NULL) return NULL;
    memcpy(pb, buf, (int)strlen(buf)+1);

    pn = (char*)malloc(strlen(nd)+1);
    if (pn==NULL) {
        free(pb);
        return NULL;
    }
    memcpy(pn, nd, (int)strlen(nd)+1);

    upper_string(pb);
    upper_string(pn);

    pp = strstr(pb, pn);
    if (pp!=NULL) {
        pp = (pp - pb) + (char*)buf;
    }
    free(pb);
    free(pn);

    return pp;
}


/**
int  ex_strncmp(const char* dat, const char* key, int len) 

拡張文字比較

@param  dat   比べる文字列1．
@param  key   比べる文字列2．
@param  len    1以上 一致させる長さ．
@n             0     完全一致．
@n            -1     dat の長さに合わせる．
@n            -2     key の長さに合わせる．
  
@retval TRUE  一致した
@retval FALSE 一致しなかった
*/
int  ex_strncmp(const char* dat, const char* key, int len) 
{
    if (dat==NULL || key==NULL) return FALSE;

    if (len==0) {
        if (!strcmp(dat, key)) return TRUE;
    }
    else if (len>0) {
        if (!strncmp(dat, key, len)) return TRUE;
    }
    else if (len<0) {
        int sz;
        if (len==-1) sz = (int)strlen(dat);
        else         sz = (int)strlen(key);
        if (!strncmp(dat, key, sz)) return TRUE;
    }
    
    return FALSE;
}


/**
int  ex_strncasecmp(const char* dat, const char* key, int len) 

拡張文字比較．ケース無視．

@param  dat   比べる文字列1．
@param  key   比べる文字列2．
@param  len    1以上 一致させる長さ．
@n             0     完全一致．
@n            -1     dat の長さに合わせる．
@n            -2     key の長さに合わせる．
  
@retval TRUE  一致した
@retval FALSE 一致しなかった
*/
int  ex_strncasecmp(const char* dat, const char* key, int len) 
{
    if (dat==NULL || key==NULL) return FALSE;

    if (len==0) {
        if (!strcasecmp(dat, key)) return TRUE;
    }
    else if (len>0) {
        if (!strncasecmp(dat, key, len)) return TRUE;
    }
    else if (len<0) {
        int sz;
        if (len==-1) sz = (int)strlen(dat);
        else         sz = (int)strlen(key);
        if (!strncasecmp(dat, key, sz)) return TRUE;
    }
    
    return FALSE;
}


/**
int  ex_strnrvscmp(const char* dat, const char* key, int len) 

拡張文字比較．後ろから比べる．

@param  dat   比べる文字列1．
@param  key   比べる文字列2．
@param  len    1以上 一致させる長さ．
@n             0     完全一致．
@n            -1     dat の長さに合わせる．
@n            -2     key の長さに合わせる．
   
@retval TRUE  一致した
@retval FALSE 一致しなかった
*/
int  ex_strnrvscmp(const char* dat, const char* key, int len) 
{
    if (dat==NULL || key==NULL) return FALSE;

    if (len==0) {
        if (!strcmp(dat, key)) return TRUE;
    }
    else if (len>0) {
        if (!strnrvscmp(dat, key, len)) return TRUE;
    }
    else if (len<0) {
        int sz;
        if (len==-1) sz = (int)strlen(dat);
        else         sz = (int)strlen(key);
        if (!strnrvscmp(dat, key, sz)) return TRUE;
    }
    
    return FALSE;
}


/**
int  ex_strncaservscmp(const char* dat, const char* key, int len) 

拡張文字比較．後ろから比べる．ケース無視．

@param  dat   比べる文字列1．
@param  key   比べる文字列2．
@param  len    1以上 一致させる長さ．
@n             0     完全一致．
@n            -1     dat の長さに合わせる．
@n            -2     key の長さに合わせる．

@retval TRUE  一致した
@retval FALSE 一致しなかった
*/
int  ex_strncaservscmp(const char* dat, const char* key, int len) 
{
    if (dat==NULL || key==NULL) return FALSE;

    if (len==0) {
        if (!strcasecmp(dat, key)) return TRUE;
    }
    else if (len>0) {
        if (!strncaservscmp(dat, key, len)) return TRUE;
    }
    else if (len<0) {
        int sz;
        if (len==-1) sz = (int)strlen(dat);
        else         sz = (int)strlen(key);
        if (!strncaservscmp(dat, key, sz)) return TRUE;
    }
    
    return FALSE;
}


/**
char*  chomp(char* buf)

最初の改行コード以降を無視する．最初の改行コードのある場所に '@\0' を代入する．

@param[in,out]  buf  改行を無効にする文字列．
@return 処理された buf[] へのポインタ．
*/
char*  chomp(char* buf)
{
    int i, len;
    
    if (buf==NULL) return NULL;

    len = (int)strlen(buf);
    for (i=0; i<len; i++) {
        if (buf[i]==CHAR_LF || buf[i]==CHAR_CR) {
            buf[i] = '\0';
            return buf;
        }
    }
    return buf;
}


/**
char*  skip_chars(char* pp, const char* check)

ppの指す文字列中で，check[]に格納されたいずれかの文字までポインタをスキップさせる．@n
ただし，" ", ' ' 内に該当文字があった場合，それらは無視される．

@param  pp     文字列の先頭ポインタ
@param  check  スキップする文字を格納した文字列．
@return check[]の中で最初に見つかった文字へのポインタ．
*/
char*  skip_chars(char* pp, const char* check)
{
    int  n, sqf = 0, dqf = 0;

    n = (int)strlen(check);

    while (*pp!='\0') {
        while (*pp=='\\') pp += pp[1]=='\0' ? 1 : 2;
        //
        if (*pp!='\0') {
            if      (!sqf && *pp=='\"') dqf = 1 - dqf;
            else if (!dqf && *pp=='\'') sqf = 1 - sqf;

            else if (!sqf && !dqf) {
                int i;
                for (i=0; i<n; i++) {
                    if (*pp==check[i]) return pp;
                }
            }
            pp++;
        }
    }

    return NULL;
}


/**
char*  skip_char(char* pp, char cc)

文字列 pp の中で，次の cc までポインタをスキップさせる．@n
ただし，" ", ' ' 内に該当文字があった場合，それらは無視される．

@param  pp   文字列の先頭ポインタ
@param  cc   スキップする文字を格納した文字列．
@return check[]の中で最初に見つかった文字へのポインタ．
*/
char*  skip_char(char* pp, char cc)
{
    int  sqf = 0, dqf = 0;

    while (*pp!='\0') {
        while (*pp=='\\') pp += pp[1]=='\0' ? 1 : 2;
        //
        if (*pp!='\0') {
            if      (!sqf && *pp=='\"') dqf = 1 - dqf;
            else if (!dqf && *pp=='\'') sqf = 1 - sqf;
            else if (!sqf && !dqf && *pp==cc) return pp;
            pp++;
        }
    }

    return pp;
}


/**
char*   skip_char_pair(char* pp, char pair, char end)

pair から始まって end で閉じるまで，ポインタをスキップさせる．ただし " " と ' ' 内は完全スキップ@n
pair と end は対になっている必要がある．@n
pp は pair の位置を指しているのが望ましい．指していなくても動くけど．．．．@n

ペアの end がない場合は '@\0' へのポインタを返す．

@param pp    操作対象の文字列
@param pair  ペアとなる最初の文字 
@param end   ペアとなる最後の文字
@return ペアとなった最後の文字へのポインタ

@code
pt = skip_char_pair(pp, '<', '>');
@endcode
*/
char*   skip_char_pair(char* pp, char pair, char end)
{
    int cnt = 0, sqf = 0, dqf = 0;

    if (*pp==pair) {
        cnt = 1;
        pp++;
    }

    while (*pp!='\0') {
        while (*pp=='\\') pp += pp[1]=='\0' ? 1 : 2;
        //
        if (*pp!='\0') {
            if      (!sqf && *pp=='\"') dqf = 1 - dqf;
            else if (!dqf && *pp=='\'') sqf = 1 - sqf;

            else if (!sqf && !dqf) {
                if      (*pp==end)  cnt--;
                else if (*pp==pair) cnt++;
                if (cnt==0) return pp;
            }
            pp++;
        }
    }

    return pp;
}


/**
char*  skip_string_end(char* pp)

文字列の最後までポインタをスキップする．@n
ppの指す文字列 "〜" または '〜' の最後の クォーテーションへのポインタ

@param  pp   文字列の先頭の クォーテーションへのポインタ 
@return      文字列の最後の クォーテーションへのポインタ 
*/
char*  skip_string_end(char* pp)
{
    char ch = *pp;

    if (*pp=='\"' || *pp=='\'') {
        pp++;
        //
        while (*pp!='\0') {
            while (*pp=='\\') pp += pp[1]=='\0' ? 1 : 2;
            //
            if (*pp!='\0') {
                if (*pp==ch) return pp;
                pp++;
            }
        }
    } 
    return pp;
}


/**
char*  pack_head_tail_char(char* mesg, char cc)

文字列の先頭のcc(複数)，終わりのcc(複数)，TAB, CR, LF を削除

文字列の先頭，終わり部分でない場所にある ccは削除されない．
返されたデータは free()する必要がある．

@param  mesg  操作対象の文字列
@param  cc    削除する文字
@return 変換後の文字列．要 free
*/
char*  pack_head_tail_char(char* mesg, char cc)
{
    int   sz;
    char* ps;
    char* pe;
    char* pp;

    if (mesg==NULL) return NULL;

    ps = mesg;
    while(*ps==cc || *ps==CHAR_TAB || *ps==CHAR_LF || *ps==CHAR_CR) ps++;
    pe = ps;
    while(*pe!='\0') pe++;
    while (pe>ps && (pe[-1]==cc || pe[-1]==CHAR_TAB || pe[-1]==CHAR_LF || pe[-1]==CHAR_CR)) pe--;

    sz = (int)(pe - ps);
    pp = (char*)malloc((size_t)(sz + 1));
    if (pp==NULL) return NULL;
    memcpy(pp, ps, sz);
    pp[sz] = '\0';

    return pp;        
}


/*
char*  pack_char(char* mesg, char cc)

文字列中及び，先頭のcc(複数)，終わりのcc(複数)，CR, LF を削除

タブは空白に変換．メッセージ中の連続する cc は 1個に変換．
返されたデータは free()する必要がある．

CR, LF も削除（無視）されるので注意．

@param  mesg  操作対象の文字列
@param  cc    削除する文字
@return 変換後の文字列．要 free
*/
/*
char*  pack_char(char* mesg, char cc)
{
    return pack_char_len(mesg, cc, -1);
}
*/


/**
char*  pack_char_len(char* mesg, char cc, int len)

文字列の一部の先頭のcc(複数)，終わりのcc(複数)，CR, LF を削除

タブは空白に変換．メッセージ中の連続する cc は 1個に変換．
返されたデータは free()する必要がある．

CR, LF も削除（無視）されるので注意．

@param  mesg  操作対象の文字列
@param  cc    削除する文字
@param  len   操作する文字列の長さ
@return 変換後の文字列．要 free
*/
char*  pack_char_len(char* mesg, char cc, int len)
{
    int i, j;
    int sf = OFF;    // 連続 cc 用のフラグ
    int ff = ON;     // 先頭の cc を無視するためのフラグ
    char* pp;

    if (mesg==NULL) return NULL;

    if (len==0) return NULL;
    if (len<0)  len = (int)strlen(mesg);
    pp = (char*)malloc(len+1);
    if (pp==NULL) return NULL;
    memset(pp, 0, len+1);

    i = j = 0;
    while(mesg[i]!='\0' && i<len) {
        if (mesg[i]==CHAR_TAB)  mesg[i] = ' ';
        if (mesg[i]!=CHAR_CR && mesg[i]!=CHAR_LF) {        // CR LF を読み飛ばす．
            if (mesg[i]==cc) {
                if (sf==OFF) {
                    sf = ON;
                    if (ff==ON) ff = OFF;
                    else  pp[j++] = mesg[i];
                }
            }
            else {
                sf = ff = OFF;
                pp[j++] = mesg[i];
            }
        }
        i++;
    }
    pp[j] = '\0';

    // 末尾の cc を削除
    i = (int)strlen(pp) - 1;
    while(i>=0) {
        if (pp[i]==cc) i--; 
        else  break;
    }
    pp[i+1] = '\0';

    return pp;
}


/**
char*  change_esc(char* mesg)

文字列中の CR, LF を @\r, @\n に変換する．
返されたデータは free()する必要がある．

@param  mesg  操作対象の文字列
@return 変換後の文字列．要 free
*/
char*  change_esc(char* mesg)
{
    int i, j;
    char* pp;

    if (mesg==NULL) return NULL;

    pp = (char*)malloc((strlen(mesg)+1)*2);
    if (pp==NULL) return NULL;
    memset(pp, 0, (strlen(mesg)+1)*2);

    i = j = 0;
    while(mesg[i]!='\0') {
        if (mesg[i]==CHAR_CR) {
            pp[j++] = '\\';
            pp[j++] = 'r';
        }
        else if (mesg[i]==CHAR_LF) {
            pp[j++] = '\\';
            pp[j++] = 'n';
        }
        else {
            pp[j++] = mesg[i];
        }
        i++;
    }
    pp[j] = '\0';
    
    return pp;
}


/**
void   replace_char(unsigned char* buf, int len, unsigned char frm, unsigned char toc)

buf中の frm (char) を tocで置き換える．

@param      buf  操作対象のデータ．バイナリも可．
@param      len  bufの領域の大きさ（長さ）'@\0'を含む．<= 0 の場合は buf を文字列として扱う．
@param      frm  変換するバイトデータ
@param      toc  変換後のバイトデータ
*/
void   replace_char(unsigned char* buf, int len, unsigned char frm, unsigned char toc)
{
    if (buf==NULL) return;
    if (len<=0) len = (int)strlen((char*)buf) + 1;

    int i;
    for (i=0; i<len; i++) {
        if (buf[i]==frm) buf[i] = toc;
    }

    return;
}


/** 
char*  replace_str(char* buf, int len, const char* frm, const char* tos)

buf中の文字列 frmを tosで置き換える．

bufには十分な領域がなければならない．frmは bufとメモリ領域が重なってはいけない．@n
失敗した場合は NULLを返し，bufの内容は変化しない．

@param[in,out]  buf  操作対象の文字列
@n               変換された文字列
@param      len  buf中の変換対象のbufの領域の大きさ（長さ）
@param      frm  変換する文字列
@param      tos  変換後の文字列

@return buf へのポインタ．失敗した場合は NULL．freeしてはいけない．
*/
char*  replace_str(char* buf, int len, const char* frm, const char* tos)
{
    char*  wrk = NULL;
    size_t i, j, slen, flen, tlen, size;

    if (buf==NULL || frm==NULL || tos==NULL) return NULL;
    slen = strlen(buf);
    if (len>0) size = (size_t)len;
    else       size = slen + 1;
    if (size==0) return NULL;           // slen+1 が桁あふれした

    wrk = (char*)malloc(size);
    if (wrk==NULL) return NULL;

    flen = strlen(frm);
    tlen = strlen(tos);

    // j<size を常に保ち，size-1-j（終端 '\0' を除いた残り容量）と比較することで桁あふれを避ける
    i = j = 0;
    while (i<slen) {
        if (flen>0 && !strncmp((const char*)(buf+i), frm, flen)){
            if (tlen>size-1-j) {        // 領域が足りない
                free(wrk);
                return NULL;
            }
            memcpy(wrk+j, tos, tlen);
            i += flen;
            j += tlen;
        }
        else {
            if (j>=size-1) {            // 終端の 1Byte を確保できない
                free(wrk);
                return NULL;
            }
            wrk[j++] = buf[i++];
        }
    }

    wrk[j] = '\0';
    memcpy(buf, wrk, j+1);
    free(wrk);

    return buf;
}


/**
char*  cut_str(char* buf, int ls, int le)

buf[ls] 〜 buf[le] を切り出してメモリに格納して返す．
返されたデータは free()する必要がある．

@param  buf  操作対象の文字列
@param  ls   切り出し開始の位置
@param  le   切り出し終了の位置

@return 切り出した文字列．要 free
*/
char*  cut_str(char* buf, int ls, int le)
{
    int   i, len;
    char* ret;

    if (buf==NULL) return NULL;

    ls  = Max(ls, 0);
    le  = Min(le, (int)strlen((const char*)buf)); 
    len = le - ls + 1;
    if (len<=0) return NULL;

    ret = (char*)malloc(len+1);
    if (ret==NULL) return NULL;
    memset(ret, 0, len+1);

    for (i=0; i<len; i++) ret[i] = buf[i+ls];

    return ret;
}


/**
char*  dup_str(char* buf)

文字列 bufの複製を作り出す．返されたデータは free()する必要がある．

@param  buf  コピー元の文字列
@return 複製された文字列．要 free
*/
char*  dup_str(char* buf)
{
    int   len;
    char* ret;

    if (buf==NULL) return NULL;

    len = (int)strlen(buf);
    ret = (char*)malloc(len+1);
    if (ret==NULL) return NULL;

    memcpy(ret, buf, len);
    ret[len] = '\0';

    return ret;
}


/**
int   is_number(unsigned char* str)

文字列が数字かどうか判定する．

@param  str  検査する文字列
@return 0: 数字でない．1: 整数．2: 小数点付き数字．
*/
int   is_number(unsigned char* str)
{
    if (str==NULL) return 0;
    int i, len = (int)strlen((char*)str);

    int cnt = 0;
    for (i=0; i<len; i++) {
        if (str[i]=='.') cnt += 1;
        else if (str[i]<'0' || str[i]>'9') return 0;
    }
    if (cnt>1) return 0;
    else if (cnt>0) return 2;
    return 1;
}


static char  _ToSTR[LDATA];        ///< 作業用（文字変換）

/**
char*  itostr(int n)

int型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  itostr(int n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%d", n);
    return _ToSTR;
}


/**
char*  ltostr(long int n)

long int型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  ltostr(long int n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%ld", n);
    return _ToSTR;
}


/**
char*  ultostr(unsigned long int n)

unsigned long int型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  ultostr(unsigned long int n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%lu", n);
    return _ToSTR;
}


/**
char*  lltostr(long long int n)

long long int型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  lltostr(long long int n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%lld", n);
    return _ToSTR;
}


/**
char*  ulltostr(unsigned long long int n)

unsigned long long int型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  ulltostr(unsigned long long int n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%llu", n);
    return _ToSTR;
}


/**
char*  ftostr(float n)

float型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  ftostr(float n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%f", n);
    return _ToSTR;
}


/**
char*  dtostr(double n)

double型 nを文字列にして返す．

@param  n  文字列に変換する値
@return 変換された文字列．free() してはいけない．
*/
char*  dtostr(double n)
{
    memset(_ToSTR, 0, LDATA);
    snprintf(_ToSTR, LDATA-1, "%f", n);
    return _ToSTR;
}


/**
char*  itostr_ts(int n)

int型 nを文字列にして返す．Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  itostr_ts(int n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%d", n);
    return str;
}


/**
char*  ltostr_ts(long int n)

long int型 nを文字列にして返す．Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  ltostr_ts(long int n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%ld", n);
    return str;
}


/**
char*  ultostr_ts(unsigned long int n)

unsigned long int型 nを文字列にして返す．Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  ultostr_ts(unsigned long int n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%lu", n);
    return str;
}


/**
char*  lltostr_ts(long long int n)

long long int型 nを文字列にして返す．Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  lltostr_ts(long long int n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%lld", n);
    return str;
}


/**
char*  ulltostr_ts(unsigned long long int n)

unsigned long long int型 nを文字列にして返す． Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  ulltostr_ts(unsigned long long int n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%llu", n);
    return str;
}


/**
char*  ftostr_ts(float n)

float型 nを文字列にして返す． Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  ftostr_ts(float n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%f", n);
    return str;
}


/**
int  snprint_real(char* buf, int len, double val, int prec)

実数 val を "%.*g" (prec は有効桁数) の書式で文字列にして buf に格納する．指数表記になる場合もある．@n
小数点はロケール (LC_NUMERIC) に依らず '.' にする（JSON，XML (xs:double)，OBJ，STL 等のファイルの数値の小数点は '.'）．@n
float の値を文字列から同じ float に戻す（往復変換する）には 9桁，double の値では 17桁が必要．

@param[out] buf   文字列を格納するバッファ．エラーの場合は空文字列になる (len>0 の場合)．
@param      len   buf の大きさ．LEN_REAL 以上あれば十分．
@param      val   変換する値．
@param      prec  有効桁数 (1〜17)．

@retval 0以上             文字列の長さ．
@retval JBXL_ARGS_ERROR   buf が NULL，len か prec が範囲外，又は val が有限でない (NaN と無限大はファイルの数値として書けない)．
@retval JBXL_ERROR        書式化に失敗した，又は buf が小さい．
*/
int  snprint_real(char* buf, int len, double val, int prec)
{
    if (buf==NULL || len<=0) return JBXL_ARGS_ERROR;
    buf[0] = '\0';
    if (prec<1 || prec>17 || !isfinite(val)) return JBXL_ARGS_ERROR;

    char num[LEN_REAL*2];
    int  n = snprintf(num, sizeof(num), "%.*g", prec, val);
    if (n<0 || n>=(int)sizeof(num)) return JBXL_ERROR;

    // 数字，符号，指数 (e) 以外の文字の並びはロケールの小数点なので '.' にする（小数点は高々 1つ）
    int  cnt = 0, dp = 0;
    for (int i=0; i<n; i++) {
        char c = num[i];
        int  numc = (c>='0' && c<='9') || c=='-' || c=='+' || c=='e' || c=='E';
        if (!numc) {
            if (dp) { buf[0] = '\0'; return JBXL_ERROR;}
            dp = 1;
            c  = '.';
            while (i+1<n && !((num[i+1]>='0' && num[i+1]<='9') || num[i+1]=='-' || num[i+1]=='+' || num[i+1]=='e' || num[i+1]=='E')) i++;
        }
        if (cnt>=len-1) { buf[0] = '\0'; return JBXL_ERROR;}
        buf[cnt++] = c;
    }
    buf[cnt] = '\0';
    return cnt;
}


/**
char*  dtostr_ts(double n)

double型 nを文字列にして返す． Thread Safe

@param  n  文字列に変換する値
@return 変換された文字列．要 free．
*/
char*  dtostr_ts(double n)
{
    char* str = NULL;
    str = (char*)malloc(LDATA);
    if (str==NULL) return NULL;

    memset(str, 0, LDATA);
    snprintf(str, LDATA-1, "%f", n);
    return str;
}


/**
int  count_lines(const char* buf)

文字列データ bufの行数を数える．
行頭が '@\0' であっても 1行と数える

@param buf 行数を数える文字列データ
@return 行数．
*/
int  count_lines(const char* buf)
{
    int i    = 0;
    int line = 0;
    
    if (buf==NULL) return 0;
    line++;

    while(buf[i]!='\0') {
        if (buf[i]==CHAR_CR) {
            line++;
            if (buf[i+1]==CHAR_LF) i++;
        }
        else if (buf[i]==CHAR_LF) {
            line++;
        }
        i++;
    }

    return line;
}


/**
int hexstr2i(const char* str)

16進数の文字列を整数に変換する．

空白は無視する．空白以外の16進数でない文字が出現したら，そこで変換を止める

@param  str  整数に変換する 16進の文字列 
@return 変換された整数
*/
int hexstr2i(const char* str)
{
    int i, ret = 0;
    if (str==NULL) return ret;

    int len = (int)strlen(str);

    for (i=0; i<len; i++) {
        if (str[i]>='0' && str[i]<='9') {
            ret = ret*16;
            ret += (int)(str[i] - '0');
        }
        else if (str[i]>='A' && str[i]<='F') {
            ret = ret*16;
            ret += (int)(str[i] - 'A') + 10;
        }
        else if (str[i]>='a' && str[i]<='f') {
            ret = ret*16;
            ret += (int)(str[i] - 'a') + 10;
        }
        else if (str[i]!=' ') {
            break;
        }
    }

    return ret;
}

///////////////////////////////////////////////////////////////////////////////

#ifndef WIN32

/**
void  init_rand(void)

/dev/urandom から乱数の系列を初期化する

/dev/urandom が読めない場合は，呼び出された時の時間(秒数)によって乱数の系列を初期化する．

@attention Windows では使用できない
*/
void  init_rand(void)
{
    FILE* fp;
    unsigned int seed;
    size_t sz;
    UNUSED(sz);

    fp = fopen("/dev/urandom", "rb");
    if (fp==NULL) {
        srand(time(NULL));
        return;
    }
    sz = fread(&seed, sizeof(unsigned int), 1, fp);
    fclose(fp);

    srand(seed);
}

#endif


/**
int  get_random_bytes(void* buf, int n)

OS の暗号論的に安全な乱数源から n バイトの乱数を得る．@n
Linux などでは /dev/urandom，Windows では BCryptGenRandom() を使う．

@param[out] buf  乱数を書き込む領域（n バイト以上）
@param      n    バイト数
@retval TRUE  成功
@retval FALSE 失敗（buf の内容は不定）
*/
int  get_random_bytes(void* buf, int n)
{
    if (buf==NULL || n<0) return FALSE;
    if (n==0) return TRUE;

#ifdef WIN32
    NTSTATUS status = BCryptGenRandom(NULL, (PUCHAR)buf, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    return status>=0 ? TRUE : FALSE;
#else
    FILE* fp = fopen("/dev/urandom", "rb");
    if (fp==NULL) return FALSE;
    size_t sz = fread(buf, 1, (size_t)n, fp);
    fclose(fp);
    return sz==(size_t)n ? TRUE : FALSE;
#endif
}


/**
char*  randstr(int n)

ランダムに A-Za-z0-9 までの文字を n文字生成する．
返されたデータは free()する必要がある．

OS の乱数源（get_random_bytes()）を使う．偏りが出ないように 248 以上の値は捨てる（62*4=248）．
OS の乱数源が使えない場合だけ rand() を使う．

@param  n  出力する文字数．
@return ランダムに生成された n文字の文字列．要 free
*/
char*  randstr(int n)
{
    static const char base[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    const int sz = (int)(sizeof(base) - 1);     // 62
    unsigned char rnd[64];

    if (n<=0 || n==INT_MAX) return NULL;
    char* pass = (char*)malloc((size_t)n + 1);
    if (pass==NULL) return pass;

    int i = 0;
    while (i<n) {
        if (!get_random_bytes(rnd, (int)sizeof(rnd))) {
            while (i<n) pass[i++] = base[rand()%sz];
            break;
        }
        for (int j=0; j<(int)sizeof(rnd) && i<n; j++) {
            if (rnd[j]>=248) continue;
            pass[i++] = base[rnd[j]%sz];
        }
    }
    pass[n] = '\0';

    return pass;
}


/**
unsigned char*  randbit(int n)

ランダムに n bitのバイナリを生成する．
返されたデータは free()する必要がある．
OS の乱数源（get_random_bytes()）を使う．使えない場合だけ rand() を使う．

@param  n  出力する bit数．
@return ランダムに生成された n bitのデータ．要 free
*/
unsigned char*  randbit(int n)
{
    int   i, sz;
    unsigned char* bin;

    if (n<0 || n>INT_MAX-7) return NULL;
    sz = (n+7)/8;
    bin = (unsigned char*)malloc(sz);
    if (bin==NULL) return NULL;

    memset(bin, 0, sz);
    if (get_random_bytes(bin, sz)) {
        if (n%8!=0) {           // 余りのビットは 0 にする（従来と同じ）
            for (i=n; i<sz*8; i++) setBit(bin, i, 0);
        }
    }
    else {
        for (i=0; i<n; i++) setBit(bin, i, rand()%2);
    }

    return bin;
}


///////////////////////////////////////////////////////////////////////////////

///
/// 64bit 変換
unsigned long long int ntohull(unsigned long long int s)
{
    if (is_little_endian()) {
        long long int d;
        uByte* src = (uByte*)&s;
        uByte* dst = (uByte*)&d;
        dst[0] = src[7];
        dst[1] = src[6];
        dst[2] = src[5];
        dst[3] = src[4];
        dst[4] = src[3];
        dst[5] = src[2];
        dst[6] = src[1];
        dst[7] = src[0];
        return d;
    }
    return s;
}


/** void  swap_byte(void* p, int s, int c)

上位バイトと下位バイトを逆順にする．

pが指す長さ sのデータを cバイトづつ逆順にする．

@param[in,out] p  データへのポインタ．
@param         s  データの長さ．バイト単位．
@param         c  逆順にするデータの長さ．バイト単位．
*/
void  swap_byte(void* p, int s, int c)
{
    int    i;
    uByte* u = (uByte*)p;
    for (i=0; i<s; i+=c) reverse_str(&u[i], c);
}

 

/**
short  swaps(unsigned short p)

short型（16bit）pの上下8bitを入れ替える．
ntohs(), htons()の代替関数．Windows用．

@param  p  入れ替える値
@return 処理後の値
*/
short  swaps(unsigned short p)
{
    short  r;
    uByte* t;
    uByte* f;
     
    t = (uByte*)&r;
    f = (uByte*)&p;
    t[0] = f[1];
    t[1] = f[0];

    return r;
}


/** int  swapl(unsigned int p)

int型 32bit pを8bitづつ逆順にする

ntohl(), htonl()の代替関数．Windows用．

@param  p  入れ替える値
@return 処理後の値
*/
int  swapl(unsigned int p)
{
    int    r;
    uByte* t;
    uByte* f;
     
    t = (uByte*)&r;
    f = (uByte*)&p;
    t[0] = f[3];
    t[1] = f[2];
    t[2] = f[1];
    t[3] = f[0];

    return r;
}


/** 
long long int swapd(unsigned long long int p)

int型 64bit pを8bitづつ逆順にする

ntohl(), htonl()の代替関数．Windows用．

@param  p  入れ替える値
@return 処理後の値
*/
long long int swapd(unsigned long long int p)
{
    long long int r;
    uByte* t;
    uByte* f;
     
    t = (uByte*)&r;
    f = (uByte*)&p;
    t[0] = f[7];
    t[1] = f[6];
    t[2] = f[5];
    t[3] = f[4];
    t[4] = f[3];
    t[5] = f[2];
    t[6] = f[1];
    t[7] = f[0];

    return r;
}


/**
void  reverse_str(uByte* p, int s)

バイト列を逆順にする．

@param[in,out] p  バイトデータへのポインタ．
@param s バイトデータの長さ．
*/
void  reverse_str(uByte* p, int s)
{
    int    i;
    uByte  c;
     
    if (s<=0) s = (int)strlen((const char*)p);

    for (i=0; i<s/2; i++) {
        c        = p[s-1-i];
        p[s-1-i] = p[i];
        p[i]     = c;
    }
}   



///////////////////////////////////////////////////////////////////////////////

/**
int  file_from_to(const char* src, const char* dst, const char* mode)

modeに従って,ファイル srcを dstにコピーする．

@param  src   コピー元(ソース)ファイル名
@param  dst   コピー先(ディスティネーション)ファイル名
@param  mode  コピー先ファイルのオープンモード．fopenに同じ．"r", "w", "a", "r+", "w+", "a+", ....

@retval 0以上                     コピーしたサイズ
@retval JBXL_MALLOC_ERROR         作業用メモリが足りない．
@retval JBXL_FILE_EXIST_ERROR     ソースファイルが存在しない．(シンボリックリンクも×)
@retval JBXL_FILE_OPEN_ERROR      ソースファイルのオープン失敗
@retval JBXL_FILE_DESTOPEN_ERROR  ディスティネーションファイルのオープン失敗
 */
int  file_from_to(const char* src, const char* dst, const char* mode)
{
    long int  sz;
    unsigned char* buf;
    FILE*  fp;
    size_t rs;
    UNUSED(rs);

    sz = file_size(src);
    if (sz<0) return JBXL_FILE_EXIST_ERROR;
    buf = (unsigned char*)malloc(sz);
    if (buf==NULL) return JBXL_MALLOC_ERROR;
    memset(buf, 0, sz);

    fp = fopen(src, "rb");
    if (fp==NULL) {
        free(buf);
        return JBXL_FILE_OPEN_ERROR;
    }
    rs = fread(buf, sz, 1, fp);
    fclose(fp);

    fp = fopen(dst, mode);
    if (fp==NULL) {
        free(buf);
        return JBXL_FILE_DESTOPEN_ERROR;
    }
    fwrite(buf, sz, 1, fp);
    fclose(fp);

    free(buf);
    return sz;
}


/**
int  fp_from_to(FILE* src, FILE* dst, long int sz)

ファイル srcを dstにコピーする．

@param  src  コピー元(ソース)のファイルポインタ
@param  dst  コピー先(ディスティネーション)のファイルポインタ
@param  sz   コピー元(ソース)のサイズ

@retval 0以上                     コピーしたサイズ
@retval JBXL_MALLOC_ERROR         作業用メモリが足りない．
@retval JBXL_ARGS_ERROR           ファイルサイズの指定がおかしい．
@retval JBXL_FILE_OPEN_ERROR      ソースファイルのオープン失敗．
@retval JBXL_FILE_DESTOPEN_ERROR  ディスティネーションファイルのオープン失敗．
 */
int  fp_from_to(FILE* src, FILE* dst, long int sz)
{
    unsigned char* buf;
    size_t rs;
    UNUSED(rs);

    if (sz<=0)     return JBXL_ARGS_ERROR;
    if (src==NULL) return JBXL_FILE_OPEN_ERROR;
    if (dst==NULL) return JBXL_FILE_DESTOPEN_ERROR;

    buf = (unsigned char*)malloc(sz);
    if (buf==NULL) return JBXL_MALLOC_ERROR;
    memset(buf, 0, sz);

    rs = fread(buf, sz, 1, src);
    sz = (int)fwrite(buf, sz, 1, dst);

    free(buf);
    return sz;
}


/**
char* get_file_name(const char* str)

フルパスからファイル名へのポインタを取り出す．
str中のポインタを返すので，free() してはいけない．

@param  str  ファイルのフルパス
@return str中のファイル名へのポインタ
*/
char* get_file_name(const char* str)
{
    if (str==NULL) return NULL;

#ifdef WIN32
    char  cc = '\\';
#else
    char  cc = '/';
#endif

    int len = (int)strlen(str);
    int sz  = 0;
    while (sz<len && str[len-1-sz]!=cc) sz++;
    char* fnm = (char*)str + len - sz; 

    return fnm;
}


/**
char* del_file_name(const char* str)

フルパスからファイル名を削除する．
strの中身を書き換えて，strを返す．free() してはいけない．

@param  str  ファイルのフルパス
@return str中のファイル名へのポインタ
*/
char* del_file_name(const char* str)
{
    if (str==NULL) return NULL;
    
#ifdef WIN32
    char  cc = '\\';
#else
    char  cc = '/';
#endif

    char* path = (char*)str;
    int len = (int)strlen(str);
    if (len==0) return NULL;
    if (len==1) {
        if (path[0]==cc) return path;
        else return NULL;
    }

    int sz = len - 1;
    while (sz>=0 && str[sz]!=cc) sz--;

    if (sz<0) {
        path[0] = '.';
        path[1] = cc;
        path[2] = '\0';
    }
    else {
        path[sz+1] = '\0';
    }

    return path;
}


/*
char* make_file_path(const char* str)

フルパスからパスを生成する．strは変化しない．要 free．

非推奨：get_file_path() を使え．

@param  str  ファイルのフルパス
@return ファイルのフルパス（ファイル名を含まない）．
*/
/*
char* make_file_path(const char* str)
{
    if (str==NULL || str[0]=='\0') return NULL;

    int len = (int)strlen(str);
    char* path = (char*)malloc(len+1);
    if (path==NULL) return NULL;
    memcpy(path, str, len+1);

#ifdef WIN32
    char  cc = '\\';
#else
    char  cc = '/';
#endif

    if (len==1) {
        if (path[0]==cc) return path;
        else {
            free(path);
            return NULL;
        }
    }

    int sz = len - 1;
    while (sz>=0 && path[sz]!=cc) sz--;

    if (sz<0) {
        if (len>=2) {
            path[0] = '.';
            path[1] = cc;
            path[2] = '\0';
        }
        else {
            free(path);
            path = NULL;
        }
    }
    else {
        path[sz+1] = '\0';
    }

    return path;
}
*/


/**
char* get_file_path(const char* str)

ファイルパスからパス部分のみを得る．strは変化しない．要 free．

@param  str  ファイルのパス
@return ファイルのパス（ファイル名を含まない）．最後の '/' または '@\' 付き
*/
char* get_file_path(const char* str)
{
    if (str==NULL || str[0]=='\0') return NULL;

    int len = (int)strlen(str);
    char* path = (char*)malloc(len + 1);
    if (path==NULL) return NULL;
    memcpy(path, str, len + 1);

    char  cc1 = '\\';
    char  cc2 = '/';

    int sz = len - 1;
    while (sz>=0 && path[sz]!=cc1 && path[sz]!=cc2) sz--;

    if (sz<0) {
        free(path);
        path = NULL;
    }
    else {
        path[sz+1] = '\0';
    }

    return path;
}


/**
char* get_file_extension(const char* str)

フルパスからファイル名の拡張子へのポインタを取り出す．

@param  str  ファイルのフルパス
@return str中のファイル名の拡張子（.を含まない）へのポインタ．拡張子がなければ NULL．
*/
char* get_file_extension(const char* str)
{
    if (str==NULL) return NULL;

    const char* end = str + strlen(str);
    for (const char* p=end; p!=str;) {
        --p;
        if (*p=='/' || *p=='\\') break;
        if (*p=='.') return p+1==end ? NULL : (char*)(p+1);
    }
    return NULL;
}


/**
char* del_file_extension(const char* str)

フルパスから拡張子を削除する．
strの中身を書き換えて，strを返す．free() してはいけない．

@param  str  ファイルのフルパス
@return str中のファイル名へのポインタ
*/
char* del_file_extension(const char* str)
{
    if (str==NULL) return NULL;
    
    char  cc = '.';
    char* path = (char*)str;

    int len = (int)strlen(path);
    int sz = len - 1;
    while (sz>=0 && path[sz]!=cc) sz--;

    if (sz<1) return path;
    path[sz] = '\0';

    return path;
}


/**
char* cut_file_extension(const char* str)

拡張子を削除したパス名を生成する．strは変化しない．要 free．

@param  str ファイルのフルパス
@return str中のファイル名へのポインタ
*/
char* cut_file_extension(const char* str)
{
    if (str==NULL) return NULL;

    char  cc = '.';
    int len = (int)strlen(str);
    char* path = (char*)malloc(len+1);
    if (path==NULL) return NULL;
    memcpy(path, str, len+1);

    int sz = len - 1;
    while (sz>=0 && path[sz]!=cc) sz--;

    if (sz<1) return path;
    path[sz] = '\0';

    return path;
}


/**
unsigned long int  file_size(const char* fn)                                              

通常のファイルの大きさを返す．シンボリックリンクなどは 0．

@param  fn  ファイル名
@return ファイルのサイズ．ファイルが異常の場合は -2. fn が NULL の場合は -1
 */
unsigned long int  file_size(const char* fn)
{
    if (fn==NULL) return -1;

    struct stat stbuf;                                               
    if (stat(fn, &stbuf)!=0) return -2;

#ifdef WIN32
    return stbuf.st_size;
#else
    if (S_ISREG(stbuf.st_mode)) return stbuf.st_size;
    else                        return -2;
#endif
}


/**
int  file_exist(const char* fn)

指定したファイルが存在して読み込み可能であれば「真」をそうでなければ「偽」を返す．

ファイルを一度オープンして確認するので，時間が掛かる．
読み込み可能なファイルを確認するのであれば，file_size()の方が（たぶん）早い．

@param  fn    ファイル名
@retval TRUE  ファイルが存在し,読みこみ可能．
@retval FALSE ファイルが存在しないか,または読みこみ不可能． 
*/
int  file_exist(const char* fn)
{
    FILE* fp;

    if (fn==NULL) return FALSE;

    if ((fp=fopen(fn,"rb"))==NULL) {
        return FALSE;
    }
    fclose(fp);
    return TRUE;
}


/**
FILE*  file_chmod_open(const char* fn, const char* fm, mode_t mode)

指定したファイルが存在して読み込み可能であれば，属性をmode へ変更した後，ファイルを fmモードでオープンしなおして，ファイルポインタを返す．@n
存在しなければ，ファイルを作成して属性を変更し，その後，ファイルを fmモードでオープンしなおして，
ファイルポインタを返す．@n
属性の指定方法については man 2 chmod を参照すること．

POSIX では，fm に対応するフラグに O_CREAT を加えて（属性 mode で）一度だけ open() し，
開いた同じファイル記述子に fchmod() してから fdopen() でストリームにする．
"w" の切り詰めは fchmod() が成功した後に ftruncate() で行う（属性を変えられない場合は内容に触れない）．
名前で開き直さないので，属性を変えたファイルと開いたファイルが別物になることはない．
fm の意味は fopen() と同じ（"w" は切り詰め，"a" は追記）．ただし従来どおり，ファイルが無ければ "r" でも作成する．

@param fn        ファイル名
@param fm        ファイルモード，"r","w","a","r+","w+","a+"（"b" は付けても良い）
@param mode      属性．see...  man 2 chmod

@retval NULL以外 オープンしたファイルポインタ
@retval NULL     失敗．
 */
FILE*  file_chmod_open(const char* fn, const char* fm, mode_t mode)
{
    FILE* fp;

#ifndef WIN32
    if (fn==NULL || fm==NULL) return NULL;

    int plus  = (strchr(fm, '+')!=NULL);
    int trunc = FALSE;
    int flags = 0;
    switch (fm[0]) {
        case 'r': flags = plus ? O_RDWR : O_RDONLY;                          break;
        case 'w': flags = plus ? O_RDWR : O_WRONLY;     trunc = TRUE;        break;
        case 'a': flags = (plus ? O_RDWR : O_WRONLY) | O_APPEND;             break;
        default:  errno = EINVAL; return NULL;
    }

    int fd = open(fn, flags | O_CREAT, mode);
    if (fd<0) return NULL;
    if (fchmod(fd, mode)!=0) {                  // 失敗した場合は（従来どおり）内容に触れずに戻る
        close(fd);
        return NULL;
    }
    if (trunc && ftruncate(fd, 0)!=0) {         // "w" の切り詰めは属性の変更に成功してから行う
        close(fd);
        return NULL;
    }
    fp = fdopen(fd, fm);
    if (fp==NULL) close(fd);
    return fp;
#else
    if (!file_exist(fn)) {
        if ((fp=fopen(fn,"wb"))==NULL) return NULL;
        fclose(fp);
    }

    fp = fopen(fn, fm);
    return fp;
#endif
}


/**
char*  temp_filename(const char* dir, int flen)

OS の乱数源（randstr()）を利用して作業用ファイルのランダムなファイル名を得る．
返されたデータは free()する必要がある．

dir が空でなく，区切り文字（/ または \）で終わっていない場合は '/' を補う．
（以前は区切り文字を補わなかったので，"/tmp" を指定すると "/tmpXXXX" になっていた）

@attention 名前を得るだけなので，ファイルを作るまでの間に同じ名前のファイルを作られる可能性がある．
           共有ディレクトリに作業ファイルを作る場合は create_temp_file() を使うこと．

@param  dir   作業ファイルを作るディレクトリ．NULL または "" ならカレントディレクトリ．
@param  flen  生成するファイル名の長さ（0以下なら 15）
@return 作業用ファイル名のフルパス．要 free．失敗した場合は NULL
 */
char*  temp_filename(const char* dir, int flen)
{
    if (dir==NULL) dir = "";
    if (flen<=0) flen = 15;

    size_t dlen = strlen(dir);
    int    sep  = (dlen>0 && dir[dlen-1]!='/' && dir[dlen-1]!='\\') ? 1 : 0;
    if (dlen>=(size_t)INT_MAX-flen-2) return NULL;
    size_t size = dlen + sep + flen + 1;

    char* fname = (char*)malloc(size);
    if (fname==NULL) return NULL;

    for (int retry=0; retry<100; retry++) {
        char* name = randstr(flen);
        if (name==NULL) break;
        snprintf(fname, size, "%s%s%s", dir, sep ? "/" : "", name);
        free(name);
        if (!file_exist(fname)) return fname;
    }

    free(fname);
    return NULL;
}


/**
FILE*  create_temp_file(const char* dir, int flen, char** path)

作業用ファイルを新規に作成して，書き込み用（バイナリ）に開く．@n
同じ名前のファイル（シンボリックリンクを含む）が既にある場合は作成しない（O_CREAT|O_EXCL）ので，
共有ディレクトリでも他人が用意したファイルに書き込むことはない．POSIX では許可属性は 0600 になる．

@param      dir    作業ファイルを作るディレクトリ．NULL または "" ならカレントディレクトリ．
@param      flen   ファイル名の長さ（0以下なら 15）
@param[out] path   作成したファイルのパス．要 free．失敗した場合は NULL
@return 開いたファイルのポインタ．fclose() すること．失敗した場合は NULL
*/
FILE*  create_temp_file(const char* dir, int flen, char** path)
{
    if (path==NULL) return NULL;
    *path = NULL;

    for (int retry=0; retry<100; retry++) {
        char* fname = temp_filename(dir, flen);
        if (fname==NULL) return NULL;

#ifdef WIN32
        int fd = _open(fname, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
        int fd = open(fname, O_WRONLY | O_CREAT | O_EXCL, 0600);
#endif
        if (fd<0) {
            int err = errno;
            free(fname);
            if (err==EEXIST) continue;      // 名前が重なった（作られた）．別の名前で作り直す
            return NULL;
        }

#ifdef WIN32
        FILE* fp = _fdopen(fd, "wb");
        if (fp==NULL) _close(fd);
#else
        FILE* fp = fdopen(fd, "wb");
        if (fp==NULL) close(fd);
#endif
        if (fp==NULL) {
            unlink(fname);
            free(fname);
            return NULL;
        }
        *path = fname;
        return fp;
    }

    return NULL;
}


/**
unsigned char*  read_file(const char* fname, long unsigned int* size)

ファイルを読み込んで，データへのポインタを返す．

@param  fname ファイル名
@param  size 読み込んだデータのサイズを返す．
@return 読み込んだデータへのポインタ．
*/
unsigned char*  read_file(const char* fname, long unsigned int* size)
{
    if (size==NULL) return NULL;
    *size = 0;
    unsigned long length = file_size(fname);
    if (length==0 || length==(unsigned long)-1 || length==(unsigned long)-2) return NULL;

    FILE* fp = fopen(fname, "rb");
    if (fp==NULL) return NULL;

    unsigned char* buf = (unsigned char*)malloc(length);
    if (buf==NULL) {
        fclose(fp);
        return NULL;
    }
    size_t count = fread(buf, 1, length, fp);
    fclose(fp);
    if (count!=length) {
        free(buf);
        return NULL;
    }

    *size = length;
    return buf;
}


/**
unsigned long int  write_file(const char* fname, unsigned char* buf, long unsigned int size)

ファイルにデータを書き込む

@param   fname ファイル名．
@param   buf  書き込むデータへのポインタ．
@param   size 書き込むデータのサイズ．
@return  実際に書き込んだデータサイズ．fclose() 失敗時は 0 を返す．
*/
long unsigned int  write_file(const char* fname, unsigned char* buf, long unsigned int size)
{
    if (fname==NULL || buf==NULL || size==0) return 0;

    FILE* fp = fopen(fname, "wb");
    if (fp==NULL) return 0;

    size = (long unsigned int)fwrite(buf, 1, size, fp);
    if (fclose(fp)!=0) return 0;            // バッファの書き出しに失敗した

    return size;
}


/**
途中のディレクトリも含めて，ディレクトリを作成する（mkdir -p 相当）．

@param  path  作成するディレクトリのパス．区切り文字は '/'
@param  mode  作成するディレクトリのパーミッション
@retval JBXL_NORMAL            成功（既に存在する場合を含む）
@retval JBXL_ARGS_ERROR        path が NULL または空
@retval JBXL_MALLOC_ERROR      メモリ不足
@retval JBXL_FILE_EXIST_ERROR  途中にディレクトリでないファイルがある
@retval JBXL_DIR_MAKE_ERROR    作成できない
*/
int  mkdirp(const char* path, mode_t mode)
{
    if (path==NULL || path[0]=='\0') return JBXL_ARGS_ERROR;

    size_t lpath = strlen(path);
    char* wrk = (char*)malloc(lpath + 1);
    if (wrk==NULL) return JBXL_MALLOC_ERROR;
    memcpy(wrk, path, lpath + 1);
    while (lpath>1 && wrk[lpath-1]=='/') wrk[--lpath] = '\0';     // 末尾の '/' を削除

    size_t start = 1;               // 先頭の '/'（絶対パス）は区切りとして扱わない
#ifdef WIN32
    if (lpath>=2 && wrk[1]==':') start = 3;    // ex.) "D:/abc/xyz"
#endif

    int result = JBXL_NORMAL;
    size_t ptr;
    for (ptr=start; ptr<=lpath && result==JBXL_NORMAL; ptr++) {
        if (wrk[ptr]!='/' && wrk[ptr]!='\0') continue;
        if (wrk[ptr-1]=='/') continue;          // 連続する '/'

        char save = wrk[ptr];
        wrk[ptr] = '\0';
        struct stat stbuf;
        if (stat(wrk, &stbuf)==0) {
            if ((stbuf.st_mode & S_IFMT)!=S_IFDIR) result = JBXL_FILE_EXIST_ERROR;
        }
        else if (mkdir(wrk, mode)<0 && errno!=EEXIST) {
            result = JBXL_DIR_MAKE_ERROR;
        }
        wrk[ptr] = save;
    }

    free(wrk);
    return result;
}


#ifdef WIN32

#define  _JBXL_IO_REPARSE_TAG_MOUNT_POINT   0xA0000003UL    // ジャンクション，マウントポイント
#define  _JBXL_IO_REPARSE_TAG_SYMLINK       0xA000000CUL    // シンボリックリンク
#define  _JBXL_IO_REPARSE_TAG_LX_SYMLINK    0xA000001DUL    // WSL のシンボリックリンク
#define  _JBXL_IO_REPARSE_TAG_AF_UNIX       0x80000023UL    // AF_UNIX のソケット

/*
リパースポイントのタグ（FindFirstFileA() の dwReserved0）を返す．得られない場合（ワイルドカードを含む等）は 0．
FindFirstFileA() はリンクを辿らずにリンク自身の情報を返す．
*/
static DWORD  _win_reparse_tag(const char* path)
{
    if (strpbrk(path, "*?")!=NULL) return 0;
    WIN32_FIND_DATAA fd;
    HANDLE hf = FindFirstFileA(path, &fd);
    if (hf==INVALID_HANDLE_VALUE) return 0;
    FindClose(hf);
    if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) return 0;
    return fd.dwReserved0;
}


static int  _win_is_link_tag(DWORD tag)
{
    return (tag==_JBXL_IO_REPARSE_TAG_SYMLINK || tag==_JBXL_IO_REPARSE_TAG_MOUNT_POINT || tag==_JBXL_IO_REPARSE_TAG_LX_SYMLINK) ? TRUE : FALSE;
}


/*
fname を読み込み用に開き，同じハンドルで通常のファイル（GetFileType() が FILE_TYPE_DISK で，ディレクトリでない）で
あることを確認する．リンクは辿る．ディレクトリは FILE_FLAG_BACKUP_SEMANTICS なしでは開けない．
成功した場合は TRUE を返し，*hd に開いたハンドル（要 CloseHandle()），fsize が NULL でなければ大きさを設定する．
*/
static int  _win_open_regular_file(const char* fname, HANDLE* hd, unsigned long long* fsize)
{
    *hd = CreateFileA(fname, GENERIC_READ, FILE_SHARE_READ|FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (*hd==INVALID_HANDLE_VALUE) return FALSE;

    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileType(*hd)!=FILE_TYPE_DISK || !GetFileInformationByHandle(*hd, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_DEVICE))) {
        CloseHandle(*hd);
        *hd = INVALID_HANDLE_VALUE;
        return FALSE;
    }
    if (fsize!=NULL) *fsize = ((unsigned long long)info.nFileSizeHigh<<32) | (unsigned long long)info.nFileSizeLow;
    return TRUE;
}

#endif


/**
unsigned char*  read_file_limit(const char* fname, size_t max, size_t* size, int* err)

通常のファイルの内容を全て読み込む．ファイルが max バイトより大きい場合は失敗する．

ファイルの大きさは実際に読み込んだバイト数で判定する（stat の大きさは領域の初期値にだけ使う）．
読み込む前に，開いたファイル（同じハンドル）が通常のファイルであることを確認する（FIFO やデバイスを開いても待たない）．
<ul>
<li>POSIX: O_NONBLOCK で開き，fstat() で通常のファイルであることを確認してから，O_NONBLOCK を外して読む．</li>
<li>Windows: CreateFileA() で開き，GetFileType() が FILE_TYPE_DISK で，ディレクトリでないことを同じハンドルで確認してから
  ReadFile() で読む（名前付きパイプ，コンソール，NUL 等のデバイスは読まない）．
シンボリックリンク（Windows ではシンボリックリンク，ジャンクション）はリンク先を読む．</li>
</ul>

@param  fname  ファイル名．
@param  max    読み込む最大バイト数（SIZE_MAX-2 より大きい値は SIZE_MAX-2 とする）．
@param[out] size  読み込んだバイト数．失敗時は 0．NULL でもよい．
@param[out] err   結果．NULL でもよい．
                  JBXL_NORMAL           成功（空のファイルを含む）．
                  JBXL_ARGS_ERROR       fname が NULL．
                  JBXL_FILE_OPEN_ERROR  開けない，または通常のファイルでない．
                  JBXL_FILE_READ_ERROR  読み込みエラー．
                  JBXL_TOOLS_BUFSZ_ERROR  max バイトより大きい．
                  JBXL_MALLOC_ERROR     メモリの確保に失敗した．
@return 読み込んだデータ（末尾に '\0' を付ける．空のファイルでも NULL ではない）．要 free()．失敗時は NULL（部分的なデータは返さない）．
*/
unsigned char*  read_file_limit(const char* fname, size_t max, size_t* size, int* err)
{
    if (size!=NULL) *size = 0;
    if (err!=NULL) *err = JBXL_ARGS_ERROR;
    if (fname==NULL) return NULL;
    if (max>(size_t)-1 - 2) max = (size_t)-1 - 2;

    int result = JBXL_NORMAL;
    size_t cap = 0;
    unsigned long long fsize = 0;
#ifdef WIN32
    HANDLE hd = INVALID_HANDLE_VALUE;
    if (!_win_open_regular_file(fname, &hd, &fsize)) {
        if (err!=NULL) *err = JBXL_FILE_OPEN_ERROR;
        return NULL;
    }
#else
    int fd = open(fname, O_RDONLY|O_NONBLOCK);
    if (fd<0) {
        if (err!=NULL) *err = JBXL_FILE_OPEN_ERROR;
        return NULL;
    }
    struct stat st;
    int flags = fcntl(fd, F_GETFL);
    if (fstat(fd, &st)!=0 || !S_ISREG(st.st_mode) || flags<0 || fcntl(fd, F_SETFL, flags & ~O_NONBLOCK)<0) {
        close(fd);
        if (err!=NULL) *err = JBXL_FILE_OPEN_ERROR;
        return NULL;
    }
    if (st.st_size>0) fsize = (unsigned long long)st.st_size;
#endif
    // 領域の初期値（stat の大きさ．上限 max+1）
    if (fsize>0 && fsize<(unsigned long long)max) cap = (size_t)fsize + 1;
    else cap = (max<4095) ? max + 1 : 4096;

    unsigned char* buf = (unsigned char*)malloc(cap + 1);
    size_t len = 0;
    if (buf==NULL) result = JBXL_MALLOC_ERROR;

    while (result==JBXL_NORMAL) {
        if (len==cap) {
            if (cap>max) {                  // max+1 バイト読めた
                result = JBXL_TOOLS_BUFSZ_ERROR;
                break;
            }
            size_t ncap = (cap>max/2) ? max + 1 : cap*2;
            unsigned char* nbuf = (unsigned char*)realloc(buf, ncap + 1);
            if (nbuf==NULL) {
                result = JBXL_MALLOC_ERROR;
                break;
            }
            buf = nbuf;
            cap = ncap;
        }
#ifdef WIN32
        size_t want = cap - len;
        DWORD n = 0;
        if (want>(size_t)(1<<30)) want = (size_t)(1<<30);
        if (!ReadFile(hd, buf + len, (DWORD)want, &n, NULL)) {
            result = JBXL_FILE_READ_ERROR;
            break;
        }
        if (n==0) break;
#else
        ssize_t n = read(fd, buf + len, cap - len);
        if (n<0) {
            if (errno==EINTR) continue;
            result = JBXL_FILE_READ_ERROR;
            break;
        }
        if (n==0) break;
#endif
        len += (size_t)n;
        if (len>max) result = JBXL_TOOLS_BUFSZ_ERROR;
    }
#ifdef WIN32
    CloseHandle(hd);
#else
    close(fd);
#endif

    if (result!=JBXL_NORMAL) {
        if (buf!=NULL) free(buf);
        if (err!=NULL) *err = result;
        return NULL;
    }
    buf[len] = '\0';
    if (size!=NULL) *size = len;
    if (err!=NULL) *err = JBXL_NORMAL;
    return buf;
}


/**
int  file_status(const char* path, int follow_link)

パスの状態（存在するか，種別）を調べる．file_exist() は fopen() の成否なので，パスの存在と種別の確認にはこの関数を使う．

@param  path         パス．
@param  follow_link  TRUE: シンボリックリンクはリンク先を調べる（リンク先が無い場合は JBXL_FILE_STATUS_LINK）．
                     FALSE: シンボリックリンク自身を調べる（リンクなら JBXL_FILE_STATUS_LINK）．
                     Windows のリンクは，シンボリックリンク（ファイル・ディレクトリ），ジャンクション（マウントポイント），
                     WSL のシンボリックリンクのリパースポイント．ディレクトリへのリンクも，follow_link が FALSE なら LINK．
                     リンクでないリパースポイント（クラウドのプレースホルダ等）は属性で判定し，AF_UNIX のソケットは OTHER，
                     タグを得られないリパースポイントは（安全側に）LINK とする．
@retval JBXL_FILE_STATUS_NONE   存在しない（ENOENT，ENOTDIR．Windows では ERROR_FILE_NOT_FOUND，ERROR_PATH_NOT_FOUND）．
@retval JBXL_FILE_STATUS_REG    通常のファイル．
@retval JBXL_FILE_STATUS_DIR    ディレクトリ（follow_link が TRUE の場合は，ディレクトリへのリンクを含む）．
@retval JBXL_FILE_STATUS_LINK   シンボリックリンク（follow_link が FALSE の場合），またはリンク先の無いシンボリックリンク．
@retval JBXL_FILE_STATUS_OTHER  FIFO，デバイス，ソケット等．
@retval JBXL_ARGS_ERROR         path が NULL または空．
@retval JBXL_ERROR              調べられない（権限が無い等）．
*/
int  file_status(const char* path, int follow_link)
{
    if (path==NULL || path[0]=='\0') return JBXL_ARGS_ERROR;

#ifdef WIN32
    DWORD attr = GetFileAttributesA(path);
    if (attr==INVALID_FILE_ATTRIBUTES) {
        DWORD werr = GetLastError();
        if (werr==ERROR_FILE_NOT_FOUND || werr==ERROR_PATH_NOT_FOUND) return JBXL_FILE_STATUS_NONE;
        return JBXL_ERROR;
    }
    // リパースポイント（シンボリックリンク，ジャンクション等）の判定を，ディレクトリの判定より先に行う
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        DWORD tag = _win_reparse_tag(path);
        if (!follow_link) {
            if (tag==0 || _win_is_link_tag(tag)) return JBXL_FILE_STATUS_LINK;     // タグが不明な場合もリンクとする
            if (tag==_JBXL_IO_REPARSE_TAG_AF_UNIX) return JBXL_FILE_STATUS_OTHER;
            // その他（クラウドのプレースホルダ等．リンクではない）は属性で判定する
            if (attr & FILE_ATTRIBUTE_DIRECTORY) return JBXL_FILE_STATUS_DIR;
            if (attr & FILE_ATTRIBUTE_DEVICE) return JBXL_FILE_STATUS_OTHER;
            return JBXL_FILE_STATUS_REG;
        }
        // リンク先の情報（CreateFileA() はリンクを辿る．アクセス権 0 で開くので内容は読まない）
        HANDLE hd = CreateFileA(path, 0, FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
        if (hd==INVALID_HANDLE_VALUE) {
            DWORD werr = GetLastError();
            if (werr==ERROR_FILE_NOT_FOUND || werr==ERROR_PATH_NOT_FOUND) return JBXL_FILE_STATUS_LINK;   // リンク先が無い
            return JBXL_ERROR;
        }
        BY_HANDLE_FILE_INFORMATION info;
        BOOL ok = GetFileInformationByHandle(hd, &info);
        DWORD type = GetFileType(hd);
        CloseHandle(hd);
        if (!ok) return JBXL_ERROR;
        if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return JBXL_FILE_STATUS_DIR;
        if (type!=FILE_TYPE_DISK) return JBXL_FILE_STATUS_OTHER;
        return JBXL_FILE_STATUS_REG;
    }
    if (attr & FILE_ATTRIBUTE_DIRECTORY) return JBXL_FILE_STATUS_DIR;
    if (attr & FILE_ATTRIBUTE_DEVICE) return JBXL_FILE_STATUS_OTHER;
    return JBXL_FILE_STATUS_REG;
#else
    struct stat st;
    int ret = follow_link ? stat(path, &st) : lstat(path, &st);
    if (ret==0) {
        if (S_ISREG(st.st_mode)) return JBXL_FILE_STATUS_REG;
        if (S_ISDIR(st.st_mode)) return JBXL_FILE_STATUS_DIR;
        if (S_ISLNK(st.st_mode)) return JBXL_FILE_STATUS_LINK;
        return JBXL_FILE_STATUS_OTHER;
    }
    int lerr = errno;
    if (lerr==ENOENT || lerr==ENOTDIR) {
        if (follow_link && lstat(path, &st)==0) return JBXL_FILE_STATUS_LINK;   // リンク先の無いシンボリックリンク
        return JBXL_FILE_STATUS_NONE;
    }
    return JBXL_ERROR;
#endif
}


/**
int  is_nonempty_regular_file(const char* path)

1バイト以上読める通常のファイルか．シンボリックリンクはリンク先を調べる．
通常のファイルでない（FIFO，デバイス，名前付きパイプ等）場合は開いても待たずに FALSE を返す（開いたハンドルで種別を
確認する．read_file_limit() と同じ）．

@param  path  調べるファイルのパス
@retval TRUE   通常のファイルで，先頭の 1バイトを読めた．
@retval FALSE  存在しない，通常のファイルでない，空，読めない．
*/
int  is_nonempty_regular_file(const char* path)
{
    if (path==NULL || path[0]=='\0') return FALSE;
#ifdef WIN32
    HANDLE hd = INVALID_HANDLE_VALUE;
    if (!_win_open_regular_file(path, &hd, NULL)) return FALSE;
    unsigned char c;
    DWORD n = 0;
    int ok = (ReadFile(hd, &c, 1, &n, NULL) && n==1) ? TRUE : FALSE;
    CloseHandle(hd);
    return ok;
#else
    int fd = open(path, O_RDONLY|O_NONBLOCK);
    if (fd<0) return FALSE;
    struct stat st;
    int ok = FALSE;
    if (fstat(fd, &st)==0 && S_ISREG(st.st_mode)) {
        unsigned char c;
        ssize_t n;
        do { n = read(fd, &c, 1); } while (n<0 && errno==EINTR);
        ok = (n==1) ? TRUE : FALSE;
    }
    close(fd);
    return ok;
#endif
}


/**
int  remove_file_if_exist(const char* path)

ファイルを削除する（unlink()）．存在しない場合も成功とする．

@param  path  削除するファイルのパス．NULL と空文字列は FALSE
@retval TRUE   削除した，または存在しない（ENOENT）．
@retval FALSE  削除できない（権限が無い，ディレクトリ，Windows の共有違反等）．errno は unlink() の値のまま．
*/
int  remove_file_if_exist(const char* path)
{
    if (path==NULL || path[0]=='\0') return FALSE;
    errno = 0;
    if (unlink(path)==0) return TRUE;
    return (errno==ENOENT) ? TRUE : FALSE;
}


/**
char* double_bs(char* str) 

文字列中の バックスペース @\を 2重 @\@\ に変えた文字列を返す．
返されたデータは free()する必要がある．

@param  str  操作対象の文字列
@return 変換された文字列．失敗した場合は NULL．要 free
*/
char* double_bs(char* str) 
{
    int  i, j;
    int  len, bsn=0;
    char* buf;

    len = (int)strlen(str);
    for (i=0; i<len; i++) if (str[i]=='\\') bsn++;
    buf = (char*)malloc(len+bsn+1);
    if (buf==NULL) return NULL;
    memset(buf, 0, len+bsn+1);

    for (i=0,j=0; i<len; i++) {
        buf[j++] = str[i];
        if (str[i]=='\\') buf[j++] = '\\';
    }
    buf[j] = '\0';

    return buf;
}


/**
char*  numbering_name(const char* fmt, int n)

フォーマット fmtに従って，nを含む文字列を作り出す．
返されたデータは free()する必要がある．

@param  fmt  フォーマット用文字列．ex. "%d %f\n" see printf()
@param  n    文字に変換する整数．

@return 出力された文字列．要 free
@see printf()
*/
char*  numbering_name(const char* fmt, int n)
{
    int    len;
    char   fname[LNAME], *fo;

    memset(fname, 0, LNAME);
    snprintf(fname, LNAME-1, fmt, n);
    len = (int)strlen(fname);

    fo = (char*)malloc(len+1);
    if (fo==NULL) return NULL;

    memset(fo, 0, len+1);
    strncpy(fo, fname, len);
    return fo;
}



///////////////////////////////////////////////////////////////////////////////

/**
void kanji_convert(unsigned char* mesg)

大域変数 KnjiCodeに従って漢字コードを変換する．

@param[in,out] mesg  変換する文字列を持つ unsigned char*型データ．内容が書き換えられる．

@attention 現在は KanjiCodeが SJISの場合のみ EUCを SJISに変換する．
@see KanjiCode
 */
void kanji_convert(unsigned char* mesg)
{
    if (KanjiCode==CODE_SJIS) {
        kanji_convert_euc2sjis(mesg);
    }
}


/**
void kanji_convert_euc2sjis(unsigned char* mesg)

EUCをSJISに変換する．

@param[in,out] mesg  変換する文字列を持つ unsigned char*型データ．内容が書き換えられる．
*/
void kanji_convert_euc2sjis(unsigned char* mesg)
{
    int i = 0;
    while(mesg[i]!='\0' && mesg[i+1]!='\0'){
        if (mesg[i]>=0xa1 && mesg[i]<=0xfe){ // EUC
            euc2sjis(&mesg[i], &mesg[i+1]);
            i = i + 2;
        } 
        else  i++;
    }
}


/**
void kanji_convert_sjis2euc(unsigned char* mesg)

SJISをEUCに変換する．

@param[in,out] mesg  変換する文字列を持つ unsigned char*型データ．内容が書き換えられる．
*/
void kanji_convert_sjis2euc(unsigned char* mesg)
{
    int i = 0;
    while(mesg[i]!='\0' && mesg[i+1]!='\0'){
        // if文が変則的なのは，コンパイラで警告が出るため   (GCC) 3.3.2 20031218 
        if ((mesg[i]>=0x81 && mesg[i]<=0x9f) ||
            (mesg[i]>=0xe0 && mesg[i]<=0xfe) || mesg[i]==0xff) { // SJIS
            sjis2euc(&mesg[i], &mesg[i+1]);
            i = i + 2;
        } 
        else  i++;
    }
}


/**
void  euc2sjis(unsigned char *c1, unsigned char *c2)

漢字コード変換．EUC → SJIS
  
@param[in,out] c1  変換する文字の第一バイト．内容が書き換えられる．
@param[in,out] c2  変換する文字の第二バイト．内容が書き換えられる．
*/
void  euc2sjis(unsigned char *c1, unsigned char *c2)
{
    if (*c1%2==0) *c2 -= 0x02;
    else{
        *c2 -= 0x61;
        if (*c2>0x7e) (*c2)++;
    }

    if (*c1<0xdf) {
        (*c1)++;
        *c1 /= 2;
        *c1 += 0x30;
    }
    else {
        (*c1)++;
        *c1 /= 2;
        *c1 += 0x70;
    }
}


/**
void  sjis2euc(unsigned char *c1, unsigned char *c2)

漢字コード変換．SJIS → EUC

@param[in,out] c1  変換する文字の第一バイト．内容が書き換えられる．
@param[in,out] c2  変換する文字の第二バイト．内容が書き換えられる．
*/
void  sjis2euc(unsigned char *c1, unsigned char *c2)
{
    if (*c2<0x9f) {
        if (*c1 < 0xa0) {
            *c1 -= 0x81;
            *c1 *= 2;
            *c1 += 0xa1;
        }
            
        else {
            *c1 -= 0xe0;
            *c1 *= 2;
            *c1 += 0xdf;
        }
        if (*c2>0x7f) (*c2)--;
        *c2 += 0x61;
    }
    else {
        if (*c1<0xa0) {
            *c1 -= 0x81;
            *c1 *= 2;
            *c1 += 0xa2;
        }
        else {
            *c1 -= 0xe0;
            *c1 *= 2;
            *c1 += 0xe0;
        }
        *c2 += 2;
     }
}


/**
void  upper_string(char* str)

str中の小文字を大文字に変換する

@param[in,out] str  変換する文字列へのポインタ．内容が書き換えられる．
*/
void  upper_string(char* str)
{
    int  i;
    for (i=0; i<(int)strlen((const char*)str); i++) {
        if (str[i]>='a' && str[i]<='z') str[i] += 'A' - 'a';
    }
}


/**
unsigned char*  decode_base64(unsigned char* buf, int* sz)

bufを base64からデコードする．

ASCII の空白文字は読み飛ばす．末尾の '=' パディングは省略できる．
不正な文字，文字数，またはパディングを検出した場合は NULL を返す．

@param  buf  Base64でエンコードされた NUL 終端文字列．
@param[out] sz  デコードしたバイト数．失敗時は 0．NULL でもよい．
@return デコードされたデータ．末尾は NUL 終端．要 free()．

@par 例
@code
    "QQ" をデコードすると 'A',0x00 となる．
@endcode
*/
unsigned char*  decode_base64(unsigned char* buf, int* sz)
{
    if (sz!=NULL) *sz = 0;
    if (buf==NULL) return NULL;

    size_t input_len = strcspn((const char*)buf, "=");
    size_t capacity = input_len/4*3 + (input_len%4)*3/4;
    unsigned char* dcd = (unsigned char*)malloc(capacity+1);
    if (dcd==NULL) return NULL;

    size_t len = 0;
    unsigned int pending = 0;
    int bits = 0;
    int padding = 0;
    for (size_t i=0; buf[i]!='\0'; i++) {
        unsigned char c = buf[i];
        if (c==' ' || c=='\t' || c=='\n' || c=='\r' || c=='\f' || c=='\v') continue;
        if (c=='=') {
            if (++padding>2) goto invalid;
            continue;
        }
        if (padding!=0) goto invalid;

        unsigned int value;
        if      (c>='A' && c<='Z') value = c - 'A';
        else if (c>='a' && c<='z') value = c - 'a' + 26;
        else if (c>='0' && c<='9') value = c - '0' + 52;
        else if (c=='+')           value = 62;
        else if (c=='/')           value = 63;
        else goto invalid;

        pending = (pending << 6) | value;
        bits += 6;
        if (bits>=8) {
            bits -= 8;
            dcd[len++] = (unsigned char)(pending >> bits);
            pending &= (1U << bits) - 1;
        }
    }

    // 残り4ビットなら '=' が2個，残り2ビットなら1個．
    if (bits==6 || (padding!=0 && padding!=bits/2)) goto invalid;
    if (sz!=NULL) {
        if (len>INT_MAX) goto invalid;
        *sz = (int)len;
    }
    dcd[len] = '\0';
    return dcd;

invalid:
    free(dcd);
    return NULL;
}


/**
unsigned char*  decode_base64_strict(const unsigned char* str, int len, int* sz)

厳密な Base64 のデコード．decode_base64() と違い，パディングを省略できない．

<ul>
<li>空白（' '，'\\t'，'\\r'，'\\n'）は無視する．それ以外の Base64 の文字集合以外の文字（'\\0' を含む）はエラー．</li>
<li>空白を除いた文字数は 4の倍数．'=' は最後の 4文字の 3, 4文字目だけに置ける（"xx==" と "xxx="）．'=' の後に文字は置けない．</li>
<li>未使用のビット（"xx==" の 2文字目の下位 4bit 等）は検査しない（0 でなくても受け付ける）．</li>
<li>空白だけ（または空）の入力は 0バイトのデータとして成功する．</li>
</ul>

@param  str  Base64 の文字列．
@param  len  str の長さ．負数の場合は strlen(str)．
@param[out] sz  デコードしたバイト数．失敗時は 0．NULL でもよい．
@return デコードしたデータ（末尾に '\\0' を付ける）．要 free()．不正な入力，メモリ確保の失敗の場合は NULL．
*/
unsigned char*  decode_base64_strict(const unsigned char* str, int len, int* sz)
{
    if (sz!=NULL) *sz = 0;
    if (str==NULL) return NULL;
    if (len<0) {
        size_t sl = strlen((const char*)str);
        if (sl>(size_t)INT_MAX) return NULL;
        len = (int)sl;
    }

    // 空白以外の文字数
    int cnt = 0;
    int i;
    for (i=0; i<len; i++) {
        unsigned char c = str[i];
        if (c!=' ' && c!='\t' && c!='\r' && c!='\n') cnt++;
    }
    if (cnt%4!=0) return NULL;

    unsigned char* out = (unsigned char*)malloc((size_t)(cnt/4)*3 + 1);
    if (out==NULL) return NULL;

    int olen = 0;
    int seen = 0;           // 空白以外の文字の位置
    int pad  = 0;
    unsigned int w = 0;
    int k = 0;              // ブロック内の位置
    for (i=0; i<len; i++) {
        unsigned char c = str[i];
        if (c==' ' || c=='\t' || c=='\r' || c=='\n') continue;
        unsigned int v = 0;
        if (c=='=') {
            // パディングは最後のブロックの 3, 4文字目のみ
            if (seen<cnt-4 || k<2) goto invalid;
            pad++;
        }
        else {
            if (pad>0) goto invalid;            // パディングの後にデータ
            if      (c>='A' && c<='Z') v = c - 'A';
            else if (c>='a' && c<='z') v = c - 'a' + 26;
            else if (c>='0' && c<='9') v = c - '0' + 52;
            else if (c=='+') v = 62;
            else if (c=='/') v = 63;
            else goto invalid;
        }
        w = (w<<6) | v;
        seen++;
        if (++k==4) {
            out[olen++] = (unsigned char)((w>>16) & 0xff);
            if (pad<2) out[olen++] = (unsigned char)((w>>8) & 0xff);
            if (pad<1) out[olen++] = (unsigned char)(w & 0xff);
            w = 0;
            k = 0;
        }
    }
    out[olen] = '\0';
    if (sz!=NULL) *sz = olen;
    return out;

invalid:
    free(out);
    return NULL;
}


/**
unsigned char*  encode_base64(unsigned char* buf, int sz)

バイナリデータ bufを base64にエンコードする．

入力バッファ部が 3byte(8bit*3)の場合, 出力バッファ部は 4byte(6bit*4)となる．
入力バッファ部が 6bit境界でない場合, 6bit境界 まで 0が付加されたと見される．@n
出力バッファ部が 4byte境界でない場合, 4byte境界まで '='を付加して出力する． 
また,出力バッファ部での 60byte毎の改行は行わない．@n
一般に n byte 入力された場合, base64の出力の文字数は (n+2)/3*4 byte となる．

返されたデータは free()する必要がある．

@param  buf  base64にエンコードするデータ．
@param  sz   データの長さを示す．-1以下の場合は buf は文字列とみなす．
@return base64にエンコードされた文字列．要 free

@par 例
@code
    'A',0x00,0x01 を文字列(sz=1)とみなして符号化すると "QQ==" となる．
    'A',0x00,0x01 の 3byteを符号化(sz=3)すると "QQAB" となる．
@endcode
*/
unsigned char*  encode_base64(unsigned char* buf, int sz)
{
    static const unsigned char base[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int   i, j, len;
    unsigned char*  ecd;

    if (buf==NULL) return NULL;
    if (sz<0) len = (int)strlen((const char*)buf);
    else      len = sz;
    if (len<=0) return NULL;
    if (len>(INT_MAX-1)/4*3) return NULL;       // 出力の長さが int を越える（以前は len*8 が桁あふれしていた）

    sz  = ((len+2)/3)*4;
    ecd = (unsigned char*)malloc((size_t)sz+1);
    if (ecd==NULL) return NULL;

    // 3バイトずつ 4文字に変換する
    for (i=0, j=0; i<len; i+=3) {
        unsigned int v = (unsigned int)buf[i]<<16;
        if (i+1<len) v |= (unsigned int)buf[i+1]<<8;
        if (i+2<len) v |= (unsigned int)buf[i+2];
        ecd[j++] = base[(v>>18) & 0x3f];
        ecd[j++] = base[(v>>12) & 0x3f];
        ecd[j++] = (i+1<len) ? base[(v>>6) & 0x3f] : '=';
        ecd[j++] = (i+2<len) ? base[v & 0x3f]      : '=';
    }
    ecd[j] = '\0';

    return ecd;
}


/**
unsigned char*  decode_base64_filename(unsigned char* buf, int* sz, unsigned char cc)

bufを Base64で decodeしてバイナリデータを取り出す．ただし cc は '/' として扱う．

@param      buf  Base64 の文字列．buf の中の cc は '/' に書き換えられる
@param[out] sz   復元したデータの長さ（バイト）
@param      cc   '/' の代わりに使われている文字．0x00 を指定すると '-' とみなす
@return 復元したデータ．要 free()．失敗した場合は NULL
*/
unsigned char*  decode_base64_filename(unsigned char* buf, int* sz, unsigned char cc)
{
    if (cc==0x00) cc = '-';

    int i, len = (int)strlen((char*)buf);
    for (i=0; i<len; i++) {
        if (buf[i]==cc) buf[i] = '/';
    }

    unsigned char* dec = decode_base64(buf, sz);

    return dec;
}


/**
unsigned char*  encode_base64_filename(unsigned char* buf, int sz, unsiged char cc)

バイナリデータ bufを Base64で encodeしてファイル名を作る．ただし '/' は cc として扱う．

@param  buf  変換するデータ
@param  sz   データの長さ（バイト）
@param  cc   '/' の代わりに使う文字．0x00 を指定すると '-' を使う
@return ファイル名に使える Base64 の文字列．要 free()．失敗した場合は NULL
*/
unsigned char*  encode_base64_filename(unsigned char* buf, int sz, unsigned char cc)
{
    if (cc==0x00) cc = '-';

    unsigned char* enc = encode_base64(buf, sz);
    if (enc==NULL) return NULL;

    int i, len = (int)strlen((char*)enc);
    for (i=0; i<len; i++) {
        if (enc[i]=='/') enc[i] = cc;
    }

    return enc;
}


/**
unsigned char*  decode_urlenc(unsigned char* buf, int* sz)

buf を URLエンコードからデコードする．
返されたデータは free()する必要がある．

@param      buf  デコードする文字列．
@param[out] sz   デコードされたデータの長さを格納する変数．
@return デコードされたデータ．要 free
*/
unsigned char*  decode_urlenc(unsigned char* buf, int* sz)
{
    int i, j, len;
    unsigned char* dec;

    if (sz!=NULL) *sz = 0;
    if (buf==NULL) return NULL;

    len = (int)strlen((const char*)buf) + 1;
    dec = (unsigned char*)malloc(len);
    if (dec==NULL) return NULL;
    memset(dec, 0, len);

    i = j = 0;
    while (buf[i]!='\0') {
        if (buf[i]=='%') {
            if (buf[i+1]=='\0' || buf[i+2]=='\0') break;     // 不完全なエンコード
            dec[j++] = decode_hex(buf[i+1], buf[i+2]);
            i += 2;
        }
        else {
            if (buf[i]=='+') dec[j++] = ' ';
            else             dec[j++] = buf[i];
        }
        i++;
    }

    if (sz!=NULL) *sz = j;
    return dec;
}
                


/**
unsigned char*  encode_urlenc(unsigned char* buf, int sz)

バイナリデータ bufを URLエンコードする．

エンコードしない文字については色々な考え方があるが，最大公約数的に考えてこのプログラムでは以下のようにする．@n
エンコードしない文字  0-9, A-Z, a-z, -._

返されたデータは free()する必要がある．

@param  buf  エンコードするデータ．
@param  sz   エンコードするデータの長さ．-1以下の場合は buf は文字列とみなす．
@return エンコードされた文字列．要 free
*/
unsigned char*  encode_urlenc(unsigned char* buf, int sz)
{
    int i, j, len;
    unsigned char* enc;

    if (buf==NULL) return NULL;

    if (sz<0) sz = (int)strlen((const char*)buf);
    if (sz>(INT_MAX-1)/3) return NULL;          // 出力の長さが int を越える
    len = sz*3 + 1;
    enc = (unsigned char*)malloc(len);
    if (enc==NULL) return NULL;
    memset(enc, 0, len);

    for(i=0, j=0; i<sz; i++) {
        if (buf[i]==' ') {                                        // 半角スペース
            enc[j++] = '+';
        }
        else if ((buf[i]>=0x30 && buf[i]<=0x39) ||                // 0-9
                 (buf[i]>=0x41 && buf[i]<=0x5a) ||                // A-Z
                 (buf[i]>=0x61 && buf[i]<=0x7a) ||                // a-z
                  buf[i]=='-' || buf[i]=='.' || buf[i]=='_'){     // - . _
            enc[j++] = buf[i];
        }
        else {
            unsigned char* asc = encode_hex(buf[i]);
            if (asc==NULL) {
                free(enc);
                return NULL;
            }
            enc[j++] = '%';
            enc[j++] = asc[0];
            enc[j++] = asc[1];
            free(asc);
        }
    }

    return enc;
}    


/**
unsigned char*  decode_quoted_printable(unsigned char* buf, int* sz)

buf を quoted printableからデコードする．
返されたデータは free()する必要がある．

@param      buf  デコードする文字列．
@param[out] sz   デコードされたデータの長さを格納する変数．
@return デコードされたデータ
*/
unsigned char*  decode_quoted_printable(unsigned char* buf, int* sz)
{
    int    i, j, len;
    unsigned char*  dec;

    if (sz!=NULL) *sz = 0;
    if (buf==NULL) return NULL;

    len = (int)strlen((const char*)buf) + 1;
    dec = (unsigned char*)malloc(len);
    if (dec==NULL) return NULL;
    memset(dec, 0, len);

    i = j = 0;
    while (buf[i]!='\0') {
        if (buf[i]=='=') {
            if (buf[i+1]==CHAR_LF) {                        // ソフト改行 =LF
                i += 2;
                continue;
            }
            if (buf[i+1]=='\0' || buf[i+2]=='\0') break;     // 不完全なエンコード
            if (buf[i+1]==CHAR_CR && buf[i+2]==CHAR_LF) {   // ソフト改行 =CRLF
                i += 3;
                continue;
            }
            dec[j++] = decode_hex(buf[i+1], buf[i+2]);
            i += 2;
        }
        else {
            if (buf[i]=='_') dec[j++] = ' ';            // RFC2047
            else             dec[j++] = buf[i];
        }
        i++;
    }

    if (sz!=NULL) *sz = j;
    return dec;
}


/**
unsigned char*  encode_quoted_printable(unsigned char* buf, int sz)

バイナリデータ bufを quoted printable にエンコードする．

RFC2047 に従い，' ' は '_' にエンコードする．@n
エンコードしない文字 '=', '_' 以外の 0x21-0x7e @n
エンコードする文字   '=', '_', 0x00-0x20, 0x7f-0xff

返されたデータは free()する必要がある．

@param  buf  エンコードするデータ．
@param  sz   エンコードするデータの長さ．-1以下の場合は buf は文字列とみなす．
@return エンコードされた文字列．要 free
*/
unsigned char*  encode_quoted_printable(unsigned char* buf, int sz)
{
    int    i, j, len;
    unsigned char*  enc;

    if (sz<0) sz = (int)strlen((const char*)buf);
    if (sz>(INT_MAX-1)/3) return NULL;          // 出力の長さが int を越える
    len = sz*3 + 1;
    enc = (unsigned char*)malloc(len);
    if (enc==NULL) return NULL;
    memset(enc, 0, len);

    for (i=0, j=0; i<sz; i++) {
        if (buf[i]=='=') {        // 0x3d
            enc[j++] = '=';
            enc[j++] = '3';
            enc[j++] = 'D';
        }
        else if (buf[i]=='_') {        // 0x5f
            enc[j++] = '=';
            enc[j++] = '5';
            enc[j++] = 'F';
        }
        else if (buf[i]==' ') {        // 0x20  RFC2047
            enc[j++] = '_';
        }
        else if (buf[i]<=0x1f || buf[i]>=0x7f) {
            unsigned char* asc = encode_hex(buf[i]);
            if (asc==NULL) {
                free(enc);
                return NULL;
            }
            enc[j++] = '=';
            enc[j++] = asc[0];
            enc[j++] = asc[1];
            free(asc);
        }
        else {
            enc[j++] = buf[i];
        }
    }

    return enc;
}    


/**
unsigned char*  encode_hex(unsigned char cc)

キャラクタを16進コードの文字列に変換する．
返されたデータは free()する必要がある．

@param cc 変換するキャラクタ．

@return 新しく確保された 3byteの領域
@return [0]  16進コードの上位4Bit． 0-9,A-F
@return [1]  16進コードの下位4Bit． 0-9,A-F
@return [2]  '@\0'
@retval NULL メモリ不足．

@par 例
@code
    encode_hex(' ')  は "20" を返す．
@endcode
*/
unsigned char*  encode_hex(unsigned char cc)
{
    unsigned char* ret;
    unsigned char  pp1, pp2;
    unsigned char  base[] = "0123456789ABCDEF";

    ret = (unsigned char*)malloc(3);
    if (ret==NULL) return NULL;

    pp1 = cc >> 4;
    pp2 = cc & 0x0f;

    ret[0] = base[pp1];
    ret[1] = base[pp2];
    ret[2] = '\0';

    return ret;
}


/**
unsigned char  decode_hex(unsigned char pp1, unsigned char pp2)

16進コードをキャラクタに変換する．O-9,A-F以外が指定された場合は0とみなす．

@param  pp1  16進コードの上位4Bit． 0-9,A-F
@param  pp2  16進コードの下位4Bit． 0-9,A-F
@return 指定されたASCIIコードのキャラクタ

@code
例：decode_hex('2', '0')  は ' ' を返す．
@endcode
*/
unsigned char  decode_hex(unsigned char pp1, unsigned char pp2)
{
    unsigned char ret;

    if (pp1>=0x30 && pp1<=0x39)      pp1 -= 0x30;    // 0-9
    else if (pp1>=0x41 && pp1<=0x46) pp1 -= 0x37;    // A-F
    else if (pp1>=0x61 && pp1<=0x66) pp1 -= 0x57;    // a-f
    else                             pp1 =  0x00;

    if (pp2>=0x30 && pp2<=0x39)      pp2 -= 0x30;    // 0-9
    else if (pp2>=0x41 && pp2<=0x46) pp2 -= 0x37;    // A-F
    else if (pp2>=0x61 && pp2<=0x66) pp2 -= 0x57;    // a-f
    else                             pp2 =  0x00;

    ret = (pp1<<4) + pp2;
    return ret;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  バイト型 リングバッファ
//

/**
ringBuffer*  new_ringBuffer(int sz)

リングバッファ型変数を生成する．@n
返されたデータは del_ringBuffer() する必要がある．

@param  sz  バッファの大きさ（バイト）．0以下の場合はバッファ部を確保しない
@return 空のリングバッファ変数．要 free
@see ringBuffer, del_ringBuffer()
*/
ringBuffer*  new_ringBuffer(int sz)
{
    ringBuffer* rb;
    
    rb = (ringBuffer*)malloc(sizeof(ringBuffer));
    if (rb==NULL) return NULL;
    memset(rb, 0, sizeof(ringBuffer));
    rb->state = JBXL_NORMAL;
    
    if (sz>0) {
        rb->buf = (unsigned char*)malloc(sz);
        if (rb->buf==NULL) return rb;
        memset(rb->buf, 0, sz);
        rb->bufsz = sz;
    }
    return rb;
}


/**
void  del_ringBuffer(ringBuffer** rb)

new_ringBuffer()で作り出したリングバッファを削除する．

@param[in,out] rb  in: 削除するリングバッファポインタへのポインタ．@n
                   out: *rb はNULLになる．
@see ringBuffer, new_ringBuffer()
*/
void  del_ringBuffer(ringBuffer** rb)
{
    if (rb!=NULL && *rb!=NULL) {
        freeNull((*rb)->buf);
        free(*rb);
        *rb = NULL;
    }
}


/**
ringBuffer  init_ringBuffer()

初期化された ringBuffer変数を返す．

@return 期化された ringBuffer変数
@see ringBuffer
*/
ringBuffer  init_ringBuffer()
{
    ringBuffer  rb;

    memset(&rb, 0, sizeof(ringBuffer));
    rb.state = JBXL_NORMAL;

    return rb;
}


/**
ringBuffer  make_ringBuffer(int sz)

バッファ部が存在するリングバッファを作り出す．
バッファ部は free()する必要がある．

@param  sz  リングバッファのバッファ部のサイズ
@return 作成された ringBuffer変数．バッファ部は 要 free
*/
ringBuffer  make_ringBuffer(int sz)
{
    ringBuffer  rb;

    memset(&rb, 0, sizeof(ringBuffer));
    
    if (sz>0) {
        rb.buf = (unsigned char*)malloc(sz);
        if (rb.buf==NULL) return rb;
        memset(rb.buf, 0, sz);
        rb.bufsz = sz;
        rb.state = JBXL_NORMAL;
    }

    return rb;
}


/**
void  free_ringBuffer(ringBuffer* rb)

リングバッファのバッファ部を開放する．

@param  rb  リングバッファへのポインタ
*/
void  free_ringBuffer(ringBuffer* rb)
{
    if (rb!=NULL) {
        freeNull(rb->buf);
        memset(rb, 0, sizeof(ringBuffer));
        rb->state = JBXL_NORMAL;
    }
}


/**
void   clear_ringBuffer(ringBuffer* rb)

リングバッファ rb のデータをクリア（初期化）する．

@param  rb  リングバッファへのポインタ
*/
void   clear_ringBuffer(ringBuffer* rb)
{
    if (rb!=NULL) {
        int sz = rb->bufsz;
        unsigned char* ptr = rb->buf;
        memset(rb->buf, 0, rb->bufsz);
        memset(rb, 0, sizeof(ringBuffer));
        rb->buf   = ptr;
        rb->state = JBXL_NORMAL;
        rb->bufsz = sz;
    }
}


/**
int  put_ringBuffer(ringBuffer* rb, unsigned char* pp, int sz)

リングバッファ rb へデータを szバイト格納する．

@param[in,out]  rb  リングバッファへのポインタ
@n              @b state  JBXL_NORMAL: バッファは正常状態．JBXL_ERROR: バッファは異常な状態にある．
@param      pp  格納するデータへのポインタ．
@param      sz  格納するデータのサイズ（Byte）

@retval 0以上  書き込んだバイト数．
@retval JBXL_ARGS_ERROR         引数にNULLのデータがある．
@retval JBXL_TOOLS_BUF_ERROR    バッファ（データ格納）部の領域がない．
@retval JBXL_TOOLS_BUFSZ_ERROR  バッファ（データ格納）部の大きさがたりない．データはputされなかった．
*/
int  put_ringBuffer(ringBuffer* rb, unsigned char* pp, int sz)
{
    if (rb==NULL) return JBXL_ARGS_ERROR;
    rb->state = JBXL_NORMAL;

    if (pp==NULL || sz<0) return JBXL_ARGS_ERROR;
    if (rb->buf==NULL) return JBXL_TOOLS_BUF_ERROR;
    if (sz>rb->bufsz-rb->datasz) {          // datasz+sz は桁あふれすることがある
        rb->state = JBXL_ERROR;
        return JBXL_TOOLS_BUFSZ_ERROR;
    }

    if (sz<=rb->bufsz-rb->epoint) {
        memcpy(&(rb->buf[rb->epoint]), pp, sz);
        rb->epoint = rb->epoint + sz;
        if (rb->epoint==rb->bufsz) rb->epoint = 0;
    }
    else {
        memcpy(&(rb->buf[rb->epoint]), pp, rb->bufsz-rb->epoint);
        memcpy(rb->buf, &(pp[rb->bufsz-rb->epoint]), sz-(rb->bufsz-rb->epoint));
        rb->epoint = sz - (rb->bufsz - rb->epoint);
    }

    rb->datasz += sz;
    return sz;
}    


/**
unsigned char*  get_ringBuffer(ringBuffer* rb, int sz)

リングバッファ rb から szバイトのデータを取り出す．@n
返されたデータは free()する必要がある．

@param[in,out]  rb   リングバッファへのポインタ
@n               @b state JBXL_NORMAL: バッファは正常状態．JBXL_ERROR: バッファは異常な状態にある．
@param      sz   取り出すバイト数．

@retval NULL以外 取り出したデータへのポインタ．データサイズは sz + 1．要  free
@retval NULL     データ取得失敗．現在有効なデータサイズはszより小さい．または単に失敗した．
*/
unsigned char*  get_ringBuffer(ringBuffer* rb, int sz)
{
    unsigned char* pp;

    if (rb==NULL) return NULL;
    if (rb->buf==NULL) return NULL;
    if (sz<0 || sz>rb->datasz) return NULL;

    pp = (unsigned char*)malloc((size_t)sz+1);
    if (pp==NULL)  return NULL;
    memset(pp, 0, (size_t)sz+1);

    if (sz<=rb->bufsz-rb->spoint) {
        memcpy(pp, &(rb->buf[rb->spoint]), sz);
        rb->spoint = rb->spoint + sz;
        if (rb->spoint==rb->bufsz) rb->spoint = 0;
    }
    else {
        memcpy(pp, &(rb->buf[rb->spoint]), rb->bufsz-rb->spoint);
        memcpy(&(pp[rb->bufsz-rb->spoint]), rb->buf, sz-(rb->bufsz-rb->spoint));
        rb->spoint = sz - (rb->bufsz - rb->spoint);
    }

    rb->datasz -= sz;
    return pp;
}    


/**
int  seek_ringBuffer(ringBuffer* rb, int sz)

リングバッファ rb の読み取り開始ポインタ spoint を sz 移動させる．有効なデータの長さ datasz は sz だけ減る（戻した場合は増える）．

@param    rb   リングバッファへのポインタ
@param    sz   開始ポインタを移動させる量．負数（バック）も可．範囲は datasz-bufsz ～ datasz

@return   TRUE  : 移動に成功．
@return   FALSE : 移動に失敗（範囲外の移動を含む）．rb は変化しない．

@attention
戻した場合に，その範囲に以前のデータが残っているかどうかは検査しない．読み出した分だけを，次のデータを格納する前に戻すこと．
*/
int  seek_ringBuffer(ringBuffer* rb, int sz)
{
    if (rb==NULL) return FALSE;
    if (rb->buf==NULL) return FALSE;
    if (sz>rb->datasz || sz<rb->datasz-rb->bufsz) return FALSE;     // 戻せるのは空いている部分まで

    if  (sz>=rb->bufsz-rb->spoint) {        // spoint+sz は桁あふれすることがある
        rb->spoint = sz - (rb->bufsz - rb->spoint);
    }
    else if (rb->spoint+sz<0) {
        rb->spoint = rb->bufsz + (rb->spoint + sz);        // 負数を先に計算する（桁あふれしない）
    }
    else  {
        rb->spoint = rb->spoint + sz;
    }

    rb->datasz -= sz;
    return TRUE;
}    


/**
unsigned char*  ref_ringBuffer(ringBuffer* rb, int pos)

リングバッファ rb の spoint + pos の位置にあるデータへの参照．@n

@param  rb   リングバッファへのポインタ
@param  pos  参照するデータの spoint からの位置．0 から数える．

@return 参照データへのポインタ．pos が負の場合と，datasz 以上の場合（データが無い位置）は NULL．
*/
unsigned char*  ref_ringBuffer(ringBuffer* rb, int pos)
{
    if (rb==NULL) return NULL;
    if (rb->buf==NULL) return NULL;
    if (pos<0 || pos>=rb->datasz) return NULL;

    int rest = rb->bufsz - rb->spoint;          // spoint からバッファの終わりまで．spoint+pos は桁あふれすることがある
    if (pos<rest) return rb->buf + rb->spoint + pos;
    return rb->buf + (pos - rest);
}    



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// バイト型 メッセージストリームバッファ
//

/**
int  put_mstream(mstream* sb, unsigned char* mesg)

メッセージ（文字列）ストリーム sb へメッセージ（の一部）を格納する．@n
ここで，メッセージとは @\r@\n, @\r または @\n で区切られている文字列でのことである．

mesg の最後の @\r は，その時点でメッセージの区切りとみなす．次の mesg が @\n で始まる場合は，@\r@\n が分かれて届いたものとして
扱う（余分な空行にしない）．

@param[in,out]  sb    メッセージストリームへのポインタ
@n                @b state  JBXL_NORMAL: ストリームは正常状態．JBXL_ERROR: ストリームは異常な状態にある．
@param      mesg  格納するメッセージ，またはその一部

@retval 0以上  書き込んだバイト数（CRLFを含む．捨てた @\n も数える）
@retval JBXL_ARGS_ERROR         引数にNULLのデータがある．
@retval JBXL_TOOLS_BUF_ERROR    バッファ（データ格納）部の領域がない．
@retval JBXL_TOOLS_BUFSZ_ERROR  バッファ（データ格納）部の大きさがたりない．
*/
int  put_mstream(mstream* sb, unsigned char* mesg)
{
    int  i, n, m, cc, np=0, len, skip=0, cont=0, last;

    if (sb==NULL)   return JBXL_ARGS_ERROR;
    sb->state = JBXL_NORMAL;
    if (mesg==NULL) return JBXL_ARGS_ERROR;
    if (sb->buf==NULL) return JBXL_TOOLS_BUF_ERROR;

    // 前回の最後が CR なら，先頭の LF はその続き．読み出した後も，最後に格納したデータは epoint の直前に残っている
    last = sb->epoint>0 ? sb->epoint-1 : sb->bufsz-1;
    if (mesg[0]==CHAR_LF && sb->bufsz>0 && sb->buf[last]==CHAR_CR) {
        if (sb->datasz>0) cont = 1;         // CR はまだ読み出されていない．LF を続けて格納し，CR+LF で 1つの改行とする
        else {                              // CR の行は読出し済み．LF を捨てる
            skip = 1;
            mesg++;
        }
    }

    len = (int)strlen((const char*)mesg);
    for (i=cont, n=0, m=-1; i<len; i++) {
        if (mesg[i]==CHAR_LF || (mesg[i]==CHAR_CR && mesg[i+1]!=CHAR_LF)) {
            if (m<0) m = i;
            n++;
        }
    }
    if (sb->datano==0 && n>=1) np = (sb->epoint + m + 1) % sb->bufsz;

    cc = put_ringBuffer(sb, mesg, len);
    if (cc>=0) {
        if (sb->datano==0 && n>=1) sb->npoint = np;
        else if (cont && sb->datano==1) sb->npoint = (last + 2) % sb->bufsz;     // CR の次の LF の直後
        sb->datano += n;
    }

    if (cc<0) {
        sb->state = JBXL_ERROR;
        return cc;
    }
    if (skip && cc==0) sb->buf[last] = '\0';         // 次の LF は別の改行なので，続きとみなさないようにする
    return cc + skip;
}


/**
unsigned char*  get_mstream(mstream* sb)

メッセージ（文字列）ストリーム sb から次のメッセージを取り出す．改行コードは削除される．@n
ここで，メッセージとは @\r@\n, @\r または @\n で区切られている文字列でのことである．

@param[in,out]  sb   メッセージストリームへのポインタ
@n               @b state  JBXL_NORMAL: ストリームは正常状態．JBXL_ERROR: ストリームは異常な状態にある．（未実装）

@retval NULL以外 取り出したストリームデータへのポインタ．要 free
@retval NULL     データ取得失敗．現在有効なメッセージデータは無い．または単に失敗した．
*/
unsigned char*  get_mstream(mstream* sb)
{
    int  n, len;
    unsigned char* pp;

    if (sb==NULL) return NULL;
    sb->state = JBXL_NORMAL;
    if (sb->buf==NULL) return NULL;
    if (sb->datano==0) return NULL;

    len = sb->npoint - sb->spoint;
    if (len==0) {
        if (sb->datasz!=sb->bufsz) return NULL;
        len = sb->bufsz;                    // 1つのメッセージでバッファが一杯になっている
    }
    else if (len<0) len += sb->bufsz;

    pp = get_ringBuffer(sb, len);
    if (pp==NULL) {
        sb->state = JBXL_ERROR;
        return NULL;
    }
    chomp((char*)pp);

    sb->datano += -1;
    sb->spoint = sb->npoint;

    if (sb->datano>=1) {
        int m;
        n = sb->spoint;
        while (n!=sb->epoint) {
            m = (n + 1) % sb->bufsz;
            if (sb->buf[n]==CHAR_LF || (sb->buf[n]==CHAR_CR && (m==sb->epoint || sb->buf[m]!=CHAR_LF))) {
                sb->npoint = m;
                break;
            }
            n = m;
        }
    }

    return pp;
}


/**
unsigned char*  fgets_mstream(unsigned char* mesg, mstream* sb)

メッセージストリームからメッセージを一行だけ取り出す．

メッセージ mesg はメッセージストリームに一旦バッファリングされ，この関数により一行ずつ読み出される．@n
結果が返される時，行中の改行コードは削除され，行末には必ず @\0 が入る．@n
メッセージストリームのバッファ部が確保されていない場合は，最初に呼び出された時点で確保される．@n
一旦この関数を使用して，受信データをバッファリングしたら，最後まで読み取りには必ず同じストリームを使用して@n
この関数を呼び出さばければならない．そうで無い場合は受信データの整合性は保証されない．

@param      mesg  バッファに一旦格納されるメッセージ．NULLでも可．
@param[in,out]  sb    ストリームバッファ（リングバッファ型のストリームバッファ）．
@n                @b sb->buf バッファ部が確保さえていなければ，自動的に確保される．
@n                @b sb->state JBXL_ERROR:  メッセージストリーム操作中は異常な状態にある．
@n                @b sb->state JBXL_NODATA: メッセージストリーム中に有効なデータがない．return は NULL

@return 取り出した文字列へのポインタ
*/
unsigned char*  fgets_mstream(unsigned char* mesg, mstream* sb)
{
    int state = JBXL_NORMAL;
    unsigned char* pp;

    if (sb==NULL) return NULL;
    if (sb->buf==NULL) {
        *sb = make_mstream(RECVBUFSZ);
        if (sb->buf==NULL) return NULL;
    }

    if (mesg!=NULL) put_mstream(sb, mesg);
    if (sb->state<0) state = sb->state;

    if (sb->datano==0) {
        sb->state = JBXL_NODATA;
        return NULL;
    }
    pp = get_mstream(sb);
    
    if (sb->state>=0 && state<0) sb->state = state;
    return pp;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
//

/**
unsigned char*  uuid2guid(unsigned char* p)

バイナリの UUID を テキストのGUIDに変換する．要 free()

@param  p バイナリの UUID. 128bit
@return テキストの GUID. 要 free
*/
unsigned char*  uuid2guid(unsigned char* p)
{
    unsigned char* guid;

    if (p==NULL) return NULL;

    guid = (unsigned char*)malloc(LGUID);    // 40 = 32+4+1(\0) + α
    if (guid==NULL) return NULL;
    memset(guid, 0, LGUID);

    snprintf((char*)guid, 37, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                    p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[10],p[11],p[12],p[13],p[14],p[15]);

    return guid;
}


/**
unsigned char*  guid2uuid(unsigned char* p)

テキストのGUID をバイナリのUUID に変換する．要 free() @n
入力が GUIDの形式でない時は，処理結果は保証されない．

@param  p  テキストの GUID
@return バイナリの UUIDへのポインタ．128bit. 要 free
*/
unsigned char*  guid2uuid(unsigned char* p)
{
    int   i, j;
    unsigned char* uuid;

    if (p==NULL) return NULL;

    uuid = (unsigned char*)malloc(16);
    if (uuid==NULL) return NULL;
    memset(uuid, 0, 16);

    i = j = 0;
    while (p[i]!='\0' && j<16) {
        if (p[i]!='-' && p[i+1]!='\0') {
            unsigned char hb, lb;

            if      (p[i]>='0' && p[i]<='9')     hb = p[i] - '0';
            else if (p[i]>='a' && p[i]<='f')     hb = p[i] - 'a' + 10;
            else if (p[i]>='A' && p[i]<='F')     hb = p[i] - 'A' + 10;
            else hb = '\0';

            if      (p[i+1]>='0' && p[i+1]<='9') lb = p[i+1] - '0';
            else if (p[i+1]>='a' && p[i+1]<='f') lb = p[i+1] - 'a' + 10;
            else if (p[i+1]>='A' && p[i+1]<='F') lb = p[i+1] - 'A' + 10;
            else lb = '\0';
            
            uuid[j] = (hb<<4) + lb;
            i++;
            j++;
        }
        i++;
    }

    return uuid;
}


/**
int  is_uuid_string(const char* str)

UUID の文字列の形式（8-4-4-4-12 の 16進数．大文字・小文字の両方を許す）か．形式だけを調べる（バージョン等の意味は調べない）．

@param  str  検査する文字列（'\\0' で終端）．
@retval TRUE   36文字で，8, 13, 18, 23文字目（0から数える）が '-'，その他が 16進数の文字．
@retval FALSE  それ以外（NULL を含む）．
*/
int  is_uuid_string(const char* str)
{
    if (str==NULL) return FALSE;
    int i;
    for (i=0; i<36; i++) {
        char c = str[i];
        if (c=='\0') return FALSE;
        if (i==8 || i==13 || i==18 || i==23) {
            if (c!='-') return FALSE;
        }
        else if (!((c>='0' && c<='9') || (c>='a' && c<='f') || (c>='A' && c<='F'))) {
            return FALSE;
        }
    }
    return (str[36]=='\0') ? TRUE : FALSE;
}


/**
前後の空白（' '，'\\t'，'\\r'，'\\n'）を除いた範囲 [*b, *e) を求める．
*/
static void  _strict_trim_range(const char* str, const char** b, const char** e)
{
    const char* pb = str;
    const char* pe = str + strlen(str);
    while (pb<pe && (*pb==' ' || *pb=='\t' || *pb=='\r' || *pb=='\n')) pb++;
    while (pe>pb && (pe[-1]==' ' || pe[-1]=='\t' || pe[-1]=='\r' || pe[-1]=='\n')) pe--;
    *b = pb;
    *e = pe;
}


/**
int  str_to_int32_strict(const char* str, int* val)

10進数の文字列を int に変換する．前後の空白（' '，'\\t'，'\\r'，'\\n'）を除いた文字列全体が整数でなければならない．
符号（'+'，'-'）は許す（strtoll() と同じ）．int の範囲外はエラー．

@param  str  文字列．
@param[out] val  変換した値．失敗時は変更しない．
@retval TRUE   成功．
@retval FALSE  空，数字でない文字を含む，範囲外，NULL．
*/
int  str_to_int32_strict(const char* str, int* val)
{
    if (str==NULL || val==NULL) return FALSE;
    const char *b, *e;
    _strict_trim_range(str, &b, &e);
    if (b==e) return FALSE;
    size_t n = (size_t)(e - b);
    char* s = (char*)malloc(n + 1);
    if (s==NULL) return FALSE;
    memcpy(s, b, n);
    s[n] = '\0';

    char* end = NULL;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    int ok = !(end==s || *end!='\0' || errno==ERANGE || v<INT_MIN || v>INT_MAX);
    free(s);
    if (!ok) return FALSE;
    *val = (int)v;
    return TRUE;
}


/*
"C" ロケール (LC_NUMERIC) のオブジェクト．strtod_c()，strtof_c() で共有し，最初に必要になった時に一度だけ作る．
作成は比較交換 (POSIX は __atomic_compare_exchange_n()，Windows は InterlockedCompareExchangePointer()) で登録し，
他のスレッドが先に登録した場合は自分の作ったものを解放する．読み取りも取得 (acquire) の順序で行う．
作成に失敗した場合は登録せず，次の呼出しで再び作成を試みる．登録したオブジェクトはプロセスの終了まで解放しない
（他のスレッドが使用中の可能性があるため）．

変換の方法
- Windows: _strtod_l()，_strtof_l() に "C" ロケールのオブジェクトを指定する．
- glibc: strtod_l()，strtof_l() に "C" ロケールのオブジェクトを指定する（スレッドのロケールを切り替えない）．
- その他の POSIX: uselocale() でスレッドのロケールを一時的に "C" にして strtod()，strtof() を呼び，元のロケール
  (LC_GLOBAL_LOCALE を含む．uselocale() が返した値) に戻す．JBXL_NO_STRTOD_L を定義すると glibc でもこの方法になる（試験用）．
"C" ロケールのオブジェクトを作れない，又はスレッドのロケールを切り替えられない場合は，現在のロケールでの変換（小数点が '.' の
ロケールを含む）に戻らず，変換しない（ロケールが '.' でも，"C" と全ての解釈が同じとは限らないため）．
*/
#ifdef WIN32
static _locale_t volatile _c_numeric_locale = NULL;

static _locale_t  _get_c_numeric_locale(void)
{
    _locale_t loc = (_locale_t)InterlockedCompareExchangePointer((PVOID volatile*)&_c_numeric_locale, NULL, NULL);   // 取得 (読み取り)
    if (loc!=NULL) return loc;
    loc = _create_locale(LC_NUMERIC, "C");
    if (loc==NULL) return NULL;
    _locale_t old = (_locale_t)InterlockedCompareExchangePointer((PVOID volatile*)&_c_numeric_locale, (PVOID)loc, NULL);
    if (old!=NULL) {            // 他のスレッドが先に登録した
        _free_locale(loc);
        loc = old;
    }
    return loc;
}

#else
#if defined(__GLIBC__) && !defined(JBXL_NO_STRTOD_L)
    #define  JBXL_USE_STRTOD_L
    #ifndef __USE_GNU           // C で _GNU_SOURCE が無い場合は stdlib.h で宣言されない (glibc は常に提供する)
        #ifdef __cplusplus
        extern "C" {
        #endif
        double  strtod_l(const char* __restrict str, char** __restrict endptr, locale_t loc);
        float   strtof_l(const char* __restrict str, char** __restrict endptr, locale_t loc);
        #ifdef __cplusplus
        }
        #endif
    #endif
#endif

static locale_t _c_numeric_locale = (locale_t)0;

static locale_t  _get_c_numeric_locale(void)
{
    locale_t loc = __atomic_load_n(&_c_numeric_locale, __ATOMIC_ACQUIRE);
    if (loc!=(locale_t)0) return loc;
    loc = newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
    if (loc==(locale_t)0) return (locale_t)0;
    locale_t expected = (locale_t)0;
    if (!__atomic_compare_exchange_n(&_c_numeric_locale, &expected, loc, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        freelocale(loc);        // 他のスレッドが先に登録した
        loc = expected;
    }
    return loc;
}
#endif


/// 変換しない場合の戻り値の設定 (*endptr=str，errno は原因．不明な場合は ENOMEM)
static void  _strto_c_fail(const char* str, char** endptr, int err, int save, int* fail)
{
    if (endptr!=NULL) *endptr = (char*)str;
    *fail = TRUE;
    errno = (err!=0 && err!=save) ? err : ENOMEM;
}


/// fail: ロケールに依存しない変換ができなかった場合 TRUE (数値でない文字列は FALSE．strtod() と同じく endptr==str)
static double  _strtod_c_impl(const char* str, char** endptr, int* fail)
{
    *fail = FALSE;
    int save = errno;
#ifdef WIN32
    _locale_t loc = _get_c_numeric_locale();
    if (loc!=NULL) return _strtod_l(str, endptr, loc);
    _strto_c_fail(str, endptr, errno, save, fail);
    return 0.0;
#else
    locale_t loc = _get_c_numeric_locale();
    if (loc!=(locale_t)0) {
        errno = save;
#ifdef JBXL_USE_STRTOD_L
        return strtod_l(str, endptr, loc);
#else
        locale_t old = uselocale(loc);
        if (old!=(locale_t)0) {
            errno = save;
            double v = strtod(str, endptr);
            int err = errno;
            uselocale(old);         // 元のロケール (LC_GLOBAL_LOCALE を含む) に戻す．old は有効なので失敗しない
            errno = err;
            return v;
        }
#endif
    }
    _strto_c_fail(str, endptr, errno, save, fail);
    return 0.0;
#endif
}


/**
double  strtod_c(const char* str, char** endptr)

strtod() と同じだが，小数点は常に '.' として解釈する（ロケール (LC_NUMERIC) に依存しない）．@n
XML，JSON，LLSD，OBJ，STL 等のファイルの数値（小数点は '.'）を読む場合に使う．@n
プロセス全体のロケール (setlocale()) は変更せず，他のスレッドにも影響しない．Windows では "C" ロケールのオブジェクトを指定して
_strtod_l() を，glibc では strtod_l() を呼ぶ．その他の POSIX ではスレッド毎のロケール (uselocale()) を一時的に "C" にして
strtod() を呼び，元のスレッドのロケールに戻す．@n
"C" ロケールのオブジェクトを作れない，又はスレッドのロケールを切り替えられない場合は，他のロケールで変換を続けず（現在の
ロケールの小数点が '.' の場合も），変換しない（0.0 を返し，*endptr に str を返し，errno に原因（ENOMEM 等．不明な場合は
ENOMEM）を設定する）．数値でない文字列と区別する必要がある場合は str_to_double_finite() 等を使う．@n
それ以外の errno の扱いは strtod() と同じ（成功時は errno を変更しない．ERANGE 等は strtod() のとおり）．

@param  str     変換する文字列．
@param[out] endptr  変換を終えた位置．NULL なら返さない．
@return 変換した値．
*/
double  strtod_c(const char* str, char** endptr)
{
    int fail;
    return _strtod_c_impl(str, endptr, &fail);
}


static float  _strtof_c_impl(const char* str, char** endptr, int* fail)
{
    *fail = FALSE;
    int save = errno;
#ifdef WIN32
    _locale_t loc = _get_c_numeric_locale();
    if (loc!=NULL) return _strtof_l(str, endptr, loc);
    _strto_c_fail(str, endptr, errno, save, fail);
    return 0.0f;
#else
    locale_t loc = _get_c_numeric_locale();
    if (loc!=(locale_t)0) {
        errno = save;
#ifdef JBXL_USE_STRTOD_L
        return strtof_l(str, endptr, loc);
#else
        locale_t old = uselocale(loc);
        if (old!=(locale_t)0) {
            errno = save;
            float v = strtof(str, endptr);
            int err = errno;
            uselocale(old);
            errno = err;
            return v;
        }
#endif
    }
    _strto_c_fail(str, endptr, errno, save, fail);
    return 0.0f;
#endif
}


/**
float  strtof_c(const char* str, char** endptr)

strtof() と同じだが，小数点は常に '.' として解釈する（strtod_c() を参照．変換できない場合も同じ）．

@param      str     変換する文字列
@param[out] endptr  変換しなかった最初の文字の位置の格納先．NULL も可
@return 変換した値
*/
float  strtof_c(const char* str, char** endptr)
{
    int fail;
    return _strtof_c_impl(str, endptr, &fail);
}


/**
double  atof_c(const char* str)

atof() と同じだが，小数点は常に '.' として解釈する（strtod_c() を参照）．str が NULL なら 0.0．@n
数値でない文字列は atof() と同じく 0.0．ロケールに依存しない変換ができない場合（strtod_c() が変換しなかった原因が
ロケールの用意の失敗の場合）は，正常な値と区別できるように NaN を返す（errno は strtod_c() のとおり）．@n
NaN は失敗を正常な値と区別するためのもので，失敗の判定には使わないこと．変換の失敗（数値でない，有限でない，ロケールを
用意できない）を判定する必要がある場合は str_to_double_finite()，str_to_float_finite() を使う．

@param  str  変換する文字列
@return 変換した値．数値でない場合は 0.0，ロケールに依存しない変換ができない場合は NaN
*/
double  atof_c(const char* str)
{
    if (str==NULL) return 0.0;
    int fail;
    double v = _strtod_c_impl(str, NULL, &fail);
    if (fail) return NAN;           // ロケールに依存しない変換ができなかった
    return v;
}


/**
int  str_to_double_finite(const char* str, double* val)

文字列を有限の double に変換する．前後の空白（' '，'\\t'，'\\r'，'\\n'）を除いた文字列全体が数値でなければならない．
変換は strtod_c() で行う（小数点は常に '.'．以前は strtod() で LC_NUMERIC に依存していた）．NaN，Inf，範囲外（オーバーフロー）はエラー．

@param  str  文字列．
@param[out] val  変換した値．失敗時は変更しない．
@retval TRUE   成功．
@retval FALSE  空，数値でない文字を含む，非有限，ロケールに依存しない変換ができない（strtod_c() を参照），NULL．
*/
int  str_to_double_finite(const char* str, double* val)
{
    if (str==NULL || val==NULL) return FALSE;
    const char *b, *e;
    _strict_trim_range(str, &b, &e);
    if (b==e) return FALSE;
    size_t n = (size_t)(e - b);
    char* s = (char*)malloc(n + 1);
    if (s==NULL) return FALSE;
    memcpy(s, b, n);
    s[n] = '\0';

    char* end = NULL;
    double v = strtod_c(s, &end);       // ロケールに依存しない変換ができない場合は end==s (失敗)
    int ok = !(end==s || *end!='\0' || !isfinite(v));
    free(s);
    if (!ok) return FALSE;
    *val = v;
    return TRUE;
}


/**
int  str_to_float_finite(const char* str, float* val)

文字列を有限の float に変換する．前後の空白（' '，'\\t'，'\\r'，'\\n'）を除いた文字列全体が数値でなければならない．
str_to_double_finite() で double に変換してから float にする（float の範囲外 (|値| > FLT_MAX) はエラー．
float で 0 や非正規化数になる極小の値はエラーにしない）．

@param  str  文字列．
@param[out] val  変換した値．失敗時は変更しない．
@retval TRUE   成功．
@retval FALSE  空，数値でない文字を含む，非有限，float の範囲外，ロケールに依存しない変換ができない，NULL．
*/
int  str_to_float_finite(const char* str, float* val)
{
    if (val==NULL) return FALSE;
    double v = 0.0;
    if (!str_to_double_finite(str, &v)) return FALSE;
    if (v>(double)FLT_MAX || v<-(double)FLT_MAX) return FALSE;
    *val = (float)v;
    return TRUE;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
//

#ifndef WIN32

/**
unsigned long int get_used_memory(void)

使用中のメモリサイズを得る．
*/
unsigned long int get_used_memory(void)
{
    struct sysinfo info;
    sysinfo(&info);

    // キャッシュサイズが引けていない．
    unsigned long int mem = info.totalram - info.freeram - info.bufferram - info.sharedram;
    return mem*info.mem_unit/1024;
}


/**
unsigned long int get_free_memory(void)

未使用のメモリサイズを得る．
*/
unsigned long int get_free_memory(void)
{
    struct sysinfo info;
    sysinfo(&info);

    unsigned long int mem = info.freeram;
    return mem*info.mem_unit/1024;
}


/// memory_check() の基準となる，現在のメモリの使用量を記録する．Windows では使えない．
void  memory_check_start(void)
{
    UsedMemoryBase = get_used_memory();
}


/**
unsigned long int  memory_check(void)

memory_check_start() を呼んだ時からのメモリの使用量の増加を返す．単位は get_used_memory() と同じ．Windows では使えない．
符号なしなので，使用量が減った場合は非常に大きい値になる．
*/
unsigned long int  memory_check(void)
{
    return get_used_memory() - UsedMemoryBase;
}


#endif



///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// シグナル処理
//
#ifndef WIN32

#ifdef SIGCHLD

/**
void  set_sigterm_child(void (*handler)(int))

child プロセス終了時の処理を設定．

@param  (*handler)()  チャイルドプロセス終了時に呼び出される関数へのポインタ\@
        NULL の場合は void sigterm_child(int signal) が設定される．

@attention
シグナル関係の関数は Windowsでは使用できない
*/
void  set_sigterm_child(void (*handler)(int))
{    
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    if (handler!=NULL) sa.sa_handler = handler;
    else               sa.sa_handler = sigterm_child;

    sa.sa_flags = SA_NOCLDSTOP | SA_RESTART; 
    sigemptyset(&sa.sa_mask);
    sigaddset(&sa.sa_mask, SIGINT);     // SIGCHLD 処理中は SIGINT  をブロック
    sigaddset(&sa.sa_mask, SIGHUP);     // SIGCHLD 処理中は SIGHUP  をブロック
    sigaddset(&sa.sa_mask, SIGTERM);    // SIGCHLD 処理中は SIGTERM をブロック
    sigaction(SIGCHLD, &sa, NULL);
}


/**
void  sigterm_child(int signal)

child プロセス終了時の処理

@param  signal  ハンドラのシグナル番号．システムによって設定される．
*/
void  sigterm_child(int signal)
{
    UNUSED(signal);

    pid_t pid = 0;
    int ret;

    //DEBUG_MODE PRINT_MESG("%d is waiting for children. signal = %d\n", getpid(), signal);
    //signal = 0;        // dummy for warning of compiler

    do {    // チャイルドプロセスの終了を待つ    
        pid = waitpid(-1, &ret, WNOHANG);
    } while(pid>0);
}


/**
void  ignore_sigterm_child()

以後 child プロセスの終了を無視する．
*/
void  ignore_sigterm_child()
{    
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_IGN;
    sa.sa_flags   = 0; 
    sigemptyset(&sa.sa_mask);
    sigaction(SIGCHLD, &sa, NULL);
}


/**
void  set_sigsegv_handler(void (*handler)(int))

セグメンテーションエラー時のハンドラを設定．@n
引数に NULLを指定した場合は，ハンドラ関数として trap_segmentation_falt() を使用．

@param  (*handler)()  セグメンテーションエラー時に呼び出される関数へのポインタ
@see trap_segmentation_falt()
*/
void  set_sigsegv_handler(void (*handler)(int))
{
    struct sigaction sa;

    memset(&sa, 0, sizeof(sa));
    if (handler!=NULL) sa.sa_handler = handler;
    else               sa.sa_handler = trap_segmentation_falt;
    
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
}


/**
void  trap_segmentation_falt(int signal)

セグメンテーションエラー時にデフォルトで呼び出される関数．

@param  signal  ハンドラのシグナル番号．システムによって設定される．
*/
void  trap_segmentation_falt(int signal)
{
    PRINT_MESG("****************************************************************\n");
    PRINT_MESG("* Segmentation Falt in [%d] !!!!!\n", getpid());
    PRINT_MESG("****************************************************************\n");

    exit(signal);
}


#endif        // SIGCHLD

#endif        // NOT WIN32


///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// for MS Windows
//

#ifdef WIN32

/* see common.h

void  bzero(char* p, unsigned int n)
{
    for (unsigned int i=0; i<n; i++) *(p++) = 0x00;
}


void  bcopy(char* f, char* t, unsigned int n)
{
    for (unsigned int i=0; i<n; i++) *(t++) = *(f++);
}
*/

#endif   // WIN32



//////////////////////////////////////////////////////////////////////////////////////////////////////
// 入出力＆DEBUG
//

FILE*  FP_LogFile = NULL;
FILE*  FP_ErrFile = NULL;


/**
void  open_logfile(void)

デフォルトのログファイルをオープンする
*/
void  open_logfile(void)
{
    if (FP_LogFile!=NULL) return;

    FP_LogFile = fopen(JBXL_LOG_FILE, "a");
    return;
}


/**
void  close_logfile(void)

デフォルトのログファイルをクローズする
*/
void  close_logfile(void)
{
    if (FP_LogFile==NULL) return;

    fclose(FP_LogFile);
    FP_LogFile = NULL;

    return;
}


/**
void  print_logfile(const char* fmt, ...)

デフォルトのログファイルにデータを書き込む

ログファイルが開かれていない場合は JBXL_LOG_FILE を追記で開き，書き込んだ後に閉じる．最後に改行を付ける．開けない場合は何もしない．
@param  fmt  printf() と同じ書式
@param  ...  書式に対応する値
*/
void  print_logfile(const char* fmt, ...)
{
    int    slfopn = FALSE;

    //
    if (FP_LogFile==NULL) {
        FP_LogFile = fopen(JBXL_LOG_FILE, "a");
        if (FP_LogFile==NULL) return;
        slfopn = TRUE;
    }

    va_list args;
    va_start(args, fmt);
    vfprintf(FP_LogFile, fmt, args);
    fputc('\n', FP_LogFile);
    fflush(FP_LogFile);
    va_end(args);

    //
    if (slfopn && FP_LogFile!=NULL) {
        fclose(FP_LogFile);
        FP_LogFile = NULL;
    }

    return;
}


/**
void  open_errfile(void)

デフォルトのエラーファイルをオープンする
*/
void  open_errfile(void)
{
    if (FP_ErrFile!=NULL) return;

    FP_ErrFile = fopen(JBXL_ERR_FILE, "a");
    return;
}


/**
void  close_errfile(void)

デフォルトのエラーファイルをクローズする
*/
void  close_errfile(void)
{
    if (FP_ErrFile==NULL) return;

    fclose(FP_ErrFile);
    FP_ErrFile = NULL;

    return;
}


/**
void  print_errfile(const char* fmt, ...)

デフォルトのエラーファイルにデータを書き込む

エラーファイルが開かれていない場合は JBXL_ERR_FILE を追記で開き，書き込んだ後に閉じる．最後に改行を付ける．開けない場合は何もしない．
@param  fmt  printf() と同じ書式
@param  ...  書式に対応する値
*/
void  print_errfile(const char* fmt, ...)
{
    int    slfopn = FALSE;

    //
    if (FP_ErrFile==NULL) {
        FP_ErrFile = fopen(JBXL_ERR_FILE, "a");
        if (FP_ErrFile==NULL) return;
        slfopn = TRUE;
    }

    va_list args;
    va_start(args, fmt);
    vfprintf(FP_ErrFile, fmt, args);
    fputc('\n', FP_ErrFile);
    fflush(FP_ErrFile);
    va_end(args);

    //
    if (slfopn && FP_ErrFile!=NULL) {
        fclose(FP_ErrFile);
        FP_ErrFile = NULL;
    }

    return;
}


/**
void  print_message(const char* fmt, ...)

バッファリング無しのメッセージ出力（stderr）

@param  fmt  出力フォーマット．printf() に準拠．
@see printf()
*/
void  print_message(const char* fmt, ...)
{

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    fflush(stderr);
    va_end(args);

    return;
}


/**
void  fprint_message(FILE* fp, const char* fmt, ...)

バッファリング無しのメッセージ出力

@param  fp   出力先のファイルポインタ
@param  fmt  出力フォーマット．printf() に準拠．
@see printf()
*/
void  fprint_message(FILE* fp, const char* fmt, ...)
{

    va_list args;
    va_start(args, fmt);
    vfprintf(fp, fmt, args);
    fflush(fp);
    va_end(args);

    return;
}


#ifdef WIN32

// 出力先の関数の登録状態
#define  _MESG_CB_NONE      0       // 登録されていない
#define  _MESG_CB_ACTIVE    1       // 登録されている
#define  _MESG_CB_CHANGING  2       // 登録，解除の処理中
#define  _MESG_CB_DRAINING  3       // 解除したが，使用中のスレッドが残っている

// _mesg_func，_mesg_ctx は，_MESG_CB_CHANGING で，かつ _mesg_using が 0 の場合だけ変更する．
// 出力側は _mesg_using を増やした後で _MESG_CB_ACTIVE を確認してから参照する（Interlocked 関数はメモリバリアを兼ねる）．
static volatile LONG  _mesg_state   = _MESG_CB_NONE;
static volatile LONG  _mesg_using   = 0;            // 出力処理中のスレッドの数
static volatile LONG  _mesg_dropped = 0;
static volatile LONG  _mesg_maxlen  = 0;
static MESG_CALLBACK  _mesg_func    = NULL;
static void*          _mesg_ctx     = NULL;

static __declspec(thread) int  _mesg_in_output = 0;  // このスレッドが出力処理中（再帰の防止）


/**
int  set_message_callback(MESG_CALLBACK func, void* ctx, int maxlen)

PRINT_MESG()，PRINT_ESC()，PRINT_INFO()，PRINT_WARN()，PRINT_ERROR() の出力先の関数を登録する（MS Windows用）．

登録できる関数は，プロセスに一つだけである．登録していない場合，PRINT_*() は引数も評価せず，何もしない．@n
func には，整形済みの文字列とバイト数が渡される．種別，改行，時刻などは付加しない．

func は，出力したスレッドから直接呼び出され，複数のスレッドから同時に呼び出されることがある．
渡される文字列は，func から戻るまでの間だけ有効である．func の中で使用した PRINT_*() の出力は捨てられる．@n
func は，例外を投げたり，長時間待ったりしてはならない．捨てた場合は負数を返す（get_message_dropped() で数える）．

@param  func    出力先の関数．
@param  ctx     func にそのまま渡されるポインタ．NULL 可．所有権は呼出し側に残る．clear_message_callback() が成功するまで有効であること．
@param  maxlen  一つのメッセージの最大のバイト数（終端の NUL を除く）．これより長いメッセージは，一部ではなく全体を捨てる．

@retval JBXL_NORMAL       登録した．捨てたメッセージの数は 0 に戻る．
@retval JBXL_ARGS_ERROR   func が NULL，または maxlen が不正．
@retval JBXL_ERROR        既に登録されている．または，解除が完了していない．

@attention スレッドセーフである．
@see clear_message_callback(), get_message_dropped()
*/
int  set_message_callback(MESG_CALLBACK func, void* ctx, int maxlen)
{
    if (func==NULL || maxlen<=0 || maxlen>INT_MAX-2) return JBXL_ARGS_ERROR;
    if (InterlockedCompareExchange(&_mesg_state, _MESG_CB_CHANGING, _MESG_CB_NONE)!=_MESG_CB_NONE) return JBXL_ERROR;

    _mesg_func = func;
    _mesg_ctx  = ctx;
    InterlockedExchange(&_mesg_maxlen, (LONG)maxlen);
    InterlockedExchange(&_mesg_dropped, 0);
    InterlockedExchange(&_mesg_state, _MESG_CB_ACTIVE);

    return JBXL_NORMAL;
}


/**
int  clear_message_callback(MESG_CALLBACK func, void* ctx, unsigned int timeout)

set_message_callback() で登録した関数を解除する（MS Windows用）．

func と ctx の両方が登録時と同じ場合だけ解除する（他で登録された関数は解除しない）．@n
解除後は，新しい出力は行われない．出力処理中のスレッドがある場合は，終わるまで最大 timeout ミリ秒待つ．
JBXL_NORMAL を返した後は func が呼び出されることは無いので，ctx を解放してよい．

@param  func     登録した関数．
@param  ctx      登録したポインタ．
@param  timeout  待つ時間の最大値（ミリ秒）．

@retval JBXL_NORMAL  解除した．
@retval JBXL_NONE    登録されていない．
@retval JBXL_CANCEL  時間内に出力処理が終わらなかった．新しい出力は止まっているが，ctx はまだ使用中なので解放してはならない．
                     もう一度この関数を呼び出して，完了を確認すること．それまで新しい登録はできない．
@retval JBXL_ERROR   func または ctx が登録時と異なる．他のスレッドが登録または解除の処理中である．または，func の中から呼び出した．

@attention スレッドセーフである．
@see set_message_callback()
*/
int  clear_message_callback(MESG_CALLBACK func, void* ctx, unsigned int timeout)
{
    LONG  prev;
    ULONGLONG  start;

    if (_mesg_in_output) return JBXL_ERROR;         // 自分自身の終了を待つことになる

    prev = InterlockedCompareExchange(&_mesg_state, _MESG_CB_CHANGING, _MESG_CB_ACTIVE);
    if (prev!=_MESG_CB_ACTIVE) {
        if (prev==_MESG_CB_NONE) return JBXL_NONE;
        prev = InterlockedCompareExchange(&_mesg_state, _MESG_CB_CHANGING, _MESG_CB_DRAINING);
        if (prev==_MESG_CB_NONE) return JBXL_NONE;
        if (prev!=_MESG_CB_DRAINING) return JBXL_ERROR;
    }

    if (_mesg_func!=func || _mesg_ctx!=ctx) {
        InterlockedExchange(&_mesg_state, prev);
        return JBXL_ERROR;
    }

    start = GetTickCount64();
    while (InterlockedCompareExchange(&_mesg_using, 0, 0)!=0) {
        if (GetTickCount64()-start>=timeout) {
            InterlockedExchange(&_mesg_state, _MESG_CB_DRAINING);
            return JBXL_CANCEL;
        }
        Sleep(1);
    }

    _mesg_func = NULL;
    _mesg_ctx  = NULL;
    InterlockedExchange(&_mesg_state, _MESG_CB_NONE);

    return JBXL_NORMAL;
}


/**
int  is_message_output(void)

PRINT_*() の出力先の関数が登録されているかどうかを検査する（MS Windows用）．PRINT_*() のマクロで使用する．

@retval TRUE   登録されている．
@retval FALSE  登録されていない．または，登録，解除の処理中である．
@see set_message_callback()
*/
int  is_message_output(void)
{
    return _mesg_state==_MESG_CB_ACTIVE ? TRUE : FALSE;
}


/**
unsigned int  get_message_dropped(void)

出力できずに捨てたメッセージの数を得る（MS Windows用）．最後に set_message_callback() が成功してからの数である．

長すぎる，整形またはメモリの確保に失敗した，出力先の関数が負数を返した，出力先の関数の中で出力した，のいずれかの場合に数える．

@return 捨てたメッセージの数．
@see set_message_callback()
*/
unsigned int  get_message_dropped(void)
{
    return (unsigned int)InterlockedCompareExchange(&_mesg_dropped, 0, 0);
}


// 書式が不正な場合に，CRT がプロセスを終了させないようにする．整形関数は負数を返す．
static void  _mesg_invalid_parameter(const wchar_t* expr, const wchar_t* func, const wchar_t* file, unsigned int line, uintptr_t rsv)
{
    (void)expr; (void)func; (void)file; (void)line; (void)rsv;
}


/**
static _locale_t  _get_mesg_locale(void)

メッセージの整形に使用するロケール (LC_CTYPE が UTF-8，その他は "C") のオブジェクトを得る．

アプリケーションが setlocale() で設定したロケールに，出力が左右されないようにする．例えば，日本語 (CP932) のロケールで整形すると，
%ls の文字列は UTF-8 ではなく CP932 で出力される．@n
作成と共有の方法は _get_c_numeric_locale() と同じである．作成できない場合は "C" ロケールを使用する．
*/
static _locale_t volatile _mesg_locale = NULL;

static _locale_t  _get_mesg_locale(void)
{
    _locale_t old;
    _locale_t loc = (_locale_t)InterlockedCompareExchangePointer((PVOID volatile*)&_mesg_locale, NULL, NULL);
    if (loc!=NULL) return loc;

    loc = _create_locale(LC_CTYPE, ".UTF8");
    if (loc==NULL) return _get_c_numeric_locale();
    old = (_locale_t)InterlockedCompareExchangePointer((PVOID volatile*)&_mesg_locale, (PVOID)loc, NULL);
    if (old!=NULL) {            // 他のスレッドが先に登録した
        _free_locale(loc);
        loc = old;
    }
    return loc;
}


/**
static int  _begin_message(DWORD* lsterr, int* svderr)

出力処理を始める．登録された関数の使用権を得る．TRUE を返した場合は，必ず _end_message() を呼び出すこと．

使用権がある間は，登録の解除は完了せず，新しい登録もできないので，_mesg_func，_mesg_ctx，_mesg_maxlen は変化しない．

@param[out]  lsterr  GetLastError() の値．
@param[out]  svderr  errno の値．

@retval TRUE   使用権を得た．
@retval FALSE  登録されていない．または，出力先の関数の中から呼び出された．
*/
static int  _begin_message(DWORD* lsterr, int* svderr)
{
    *lsterr = GetLastError();
    *svderr = errno;

    if (!is_message_output()) return FALSE;
    if (_mesg_in_output) {
        InterlockedIncrement(&_mesg_dropped);
        return FALSE;
    }

    _mesg_in_output = 1;
    InterlockedIncrement(&_mesg_using);
    if (InterlockedCompareExchange(&_mesg_state, 0, 0)==_MESG_CB_ACTIVE) return TRUE;

    InterlockedDecrement(&_mesg_using);
    _mesg_in_output = 0;
    return FALSE;
}


// 出力処理を終わる．使用権を返し，errno と GetLastError() の値を元に戻す．
static void  _end_message(DWORD lsterr, int svderr)
{
    InterlockedDecrement(&_mesg_using);
    _mesg_in_output = 0;

    errno = svderr;
    SetLastError(lsterr);
}


#define  _MESG_BUF_SIZE     4097    // 最初に確保する整形用の領域の最大値


/**
static void  _put_message(const char* fmt, va_list args)

メッセージを整形し，登録された関数に渡す．_begin_message() で使用権を得てから呼び出す．

領域は，最初は _MESG_BUF_SIZE バイトまでとし，足りない場合だけ必要な大きさを調べて確保し直す．
*/
static void  _put_message(const char* fmt, va_list args)
{
    int    len = -1;
    int    max = (int)_mesg_maxlen;
    size_t sz  = (size_t)max + 1;
    char*  mesg;
    va_list  cargs;
    _locale_t loc = _get_mesg_locale();

    if (sz>_MESG_BUF_SIZE) sz = _MESG_BUF_SIZE;
    mesg = (loc!=NULL) ? (char*)malloc(sz) : NULL;
    if (mesg!=NULL) {
        _invalid_parameter_handler hndl = _set_thread_local_invalid_parameter_handler(_mesg_invalid_parameter);
        va_copy(cargs, args);
        len = _vsnprintf_l(mesg, sz, fmt, loc, cargs);          // 領域が足りない場合は負数，または sz
        va_end(cargs);
        if ((len<0 || (size_t)len>=sz) && (size_t)max>=sz) {
            free(mesg);
            mesg = NULL;
            va_copy(cargs, args);
            len = _vscprintf_l(fmt, loc, cargs);                // 必要なバイト数（終端の NUL を除く）．書式が不正なら負数
            va_end(cargs);
            if (len>=0 && len<=max) mesg = (char*)malloc((size_t)len + 1);
            if (mesg!=NULL) {
                int need = len;
                len = _vsnprintf_l(mesg, (size_t)need + 1, fmt, loc, args);
                if (len>need) len = -1;
            }
        }
        else if (len>=0 && (size_t)len>=sz) len = -1;
        _set_thread_local_invalid_parameter_handler(hndl);
    }

    if (mesg==NULL || len<0) {
        InterlockedIncrement(&_mesg_dropped);
    }
    else if (len>0) {
        mesg[len] = '\0';
        if (_mesg_func(mesg, len, _mesg_ctx)<0) InterlockedIncrement(&_mesg_dropped);
    }
    if (mesg!=NULL) free(mesg);
}


static void  _put_format(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    _put_message(fmt, args);
    va_end(args);
}


/**
void  output_message(const char* fmt, ...)

set_message_callback() で登録した関数へメッセージを出力する（MS Windows用）．通常は PRINT_*() を使用する．

登録されていない場合は何もしない．出力できないメッセージは，全体を捨てる．errno と GetLastError() の値は変更しない．

@param  fmt  出力フォーマット．printf() に準拠．文字列は UTF-8 とみなす．

@attention スレッドセーフである．
@attention 書式と引数の型は，printf() と同じく，呼出し側が一致させる必要がある．一致しない場合（数値に対する %s など）の動作は
           保証できない．不正な書式の一部は捨てられるが，全ての誤りを検出できるわけではない．
           Debug 版の CRT では，不正な書式（%n など）を指定すると，CRT の診断の表示が行われる．
@see set_message_callback(), printf()
*/
void  output_message(const char* fmt, ...)
{
    DWORD lsterr;
    int   svderr;
    va_list args;

    if (fmt==NULL || !_begin_message(&lsterr, &svderr)) return;

    va_start(args, fmt);
    _put_message(fmt, args);
    va_end(args);

    _end_message(lsterr, svderr);
    return;
}


/**
static size_t  _escape_limit(const char* mesg, size_t max, char* out, size_t outsz)

change_esc() と同じ変換を，変換後の長さが max を超えた所まで行う．変換後の長さ（終端の NUL を除く）を返す．

戻り値が max 以下の場合は全体を変換しており，max を超える場合（max + 1 または max + 2）は途中で止めている．@n
最大 max バイトの出力に必要なのは，先頭の max + 1 バイトまでなので，途中で止めても書式の結果は変わらない．

@param  mesg   変換する文字列．
@param  max    出力の最大のバイト数．SIZE_MAX - 3 以下であること．
@param  out    変換結果を格納する領域．NULL の場合は，長さだけを計算する．
@param  outsz  out の大きさ（終端の NUL を含む）．超える部分は書き込まない．
*/
static size_t  _escape_limit(const char* mesg, size_t max, char* out, size_t outsz)
{
    size_t len = 0;

    while (*mesg!='\0' && len<=max) {
        size_t n = (*mesg==CHAR_CR || *mesg==CHAR_LF) ? 2 : 1;
        if (out!=NULL) {
            if (len+n>=outsz) break;
            if (n==2) {
                out[len]   = '\\';
                out[len+1] = (*mesg==CHAR_CR) ? 'r' : 'n';
            }
            else out[len] = *mesg;
        }
        len += n;
        mesg++;
    }
    if (out!=NULL && outsz>0) out[len] = '\0';

    return len;
}

#endif


/**
void  print_escape(const char* fmt, const char* mesg)

エスケープ文字を含むメッセージの出力．(stderr)
MS Windows では，stderr ではなく set_message_callback() で登録した関数へ出力する．登録していない場合は何もしない．

現在は CR, LF のみ @\r, @\n に変換する．see change_esc()

@param  fmt   出力フォーマット．printf() に準拠．
@param  mesg  エスケープ文字を含む文字列．
@see change_esc(), printf()
*/
void  print_escape(const char* fmt, char* mesg)
{
#ifdef WIN32
    DWORD  lsterr;
    int    svderr;

    if (fmt==NULL || mesg==NULL) return;
    if (!_begin_message(&lsterr, &svderr)) return;

    // 変換から出力までを，同じ登録の使用権の中で行う
    {
        size_t max = (size_t)_mesg_maxlen;
        size_t sz  = _escape_limit(mesg, max, NULL, 0) + 1;
        char*  pp  = (char*)malloc(sz);
        if (pp!=NULL) {
            _escape_limit(mesg, max, pp, sz);
            _put_format(fmt, pp);
            free(pp);
        }
        else InterlockedIncrement(&_mesg_dropped);
    }

    _end_message(lsterr, svderr);
#else
    char* pp;

    if (fmt==NULL || mesg==NULL) return;
    
    pp = change_esc(mesg);
    if (pp==NULL) return;

    PRINT_MESG(fmt, pp);
    free(pp);
#endif
}


/**
void  fprint_escape(FILE* fp, char* fmt, char* mesg)

エスケープ文字を含むメッセージの出力．

現在は CR, LF のみ @\r, @\n に変換する．

@param  fp    出力先のファイルポインタ
@param  fmt   出力フォーマット．printf() に準拠．
@param  mesg  エスケープ文字を含む文字列．

@see change_esc(), printf()
*/
void  fprint_escape(FILE* fp, char* fmt, char* mesg)
{
    char* pp;

    if (fmt==NULL || mesg==NULL) return;
    
    pp = change_esc(mesg);
    if (pp==NULL) return;

    fprint_message(fp, fmt, pp);
    free(pp);
}


/**
void  fdump(FILE* fp, unsigned char* mesg, int n)

デバッグ用 16進ダンプ出力．

mesgの nバイトを16進表示する．n<0 の場合は 文字列とみなす．

@param  fp    出力するファイルへのポインタ．NULLの場合は stderr
@param  mesg  表示するデータ．
@param  n     表示するバイト数
*/
void  fdump(FILE* fp, unsigned char* mesg, int n)
{
    int  i, j, mod, len;
    char ascii[16];

    if (fp==NULL) fp = stderr;

    if (mesg==NULL) {
        fprintf(fp, "(Dump Data is NULL)\n");
        return;
    }

    if (n<0) len = (int)strlen((const char*)mesg);
    else     len = n;

    memset(ascii, 0x2e, 16);
    for (i=0, j=0; i<len; i++) {
        fprintf(fp, "%02x ", mesg[i]);
        if (mesg[i]>=0x20 && mesg[i]<=0x7e) ascii[j] = mesg[i];
        j++;
        if (j==16) {
            fprintf(fp, "   ");
            for (j=0; j<16; j++) {
                fprintf(fp, "%c ", ascii[j]);
            }
            fprintf(fp, "\n");
            memset(ascii, 0x2e, 16);
            j = 0;
        }
    }
                
    mod = len%16;
    if (mod>0) {                           
        for (i=0; i<17-mod; i++) fprintf(fp, "   ");
        for (i=0; i<mod; i++)    fprintf(fp, "%c ", ascii[i]);
    }                    
    fprintf(fp, "\n");
}


/**
void  print_16x(FILE* fp, unsigned char* mesg, int n)

デバッグ用 16進一行出力．

mesgの nバイトの16進を一行，空白なしで表示する．n<0 の場合は 文字列とみなす．

@param  fp    出力するファイルへのポインタ．NULLの場合は stderr
@param  mesg  表示するデータ．
@param  n     表示するバイト数
*/
void  print_16x(FILE* fp, unsigned char* mesg, int n)
{
    int  i, len;

    if (fp==NULL) fp = stderr;

    if (n<0) len = (int)strlen((const char*)mesg);
    else     len = n;

    for (i=0; i<len; i++) {
        fprintf(fp, "%02x", mesg[i]);
    }
    fprintf(fp, "\n");
}



//////////////////////////////////////////////////////////////////////////////////////////////////////
// グラフィック
//

static  char  _GraphicFileExtension[L_OCT];

/**
char*    get_graphic_extension(uWord tex)

テクスチャの種別 JBXL_TEXTURE_* から，画像ファイルの拡張子（"." を含む）を得る．

@param  tex  テクスチャの種別．ファイル形式を示すビット（0x00f0）だけを見る
@return 拡張子．該当する形式が無い場合は空文字列．関数内の静的な領域なので，free() しないこと．次の呼出しで上書きされる．
*/
char*    get_graphic_extension(uWord tex)
{
    memset(_GraphicFileExtension, 0, L_OCT);

    uWord file = tex & 0x00f0;
    if      (file==JBXL_TEXTURE_JPEG) memcpy(_GraphicFileExtension, ".jpeg", 5);
    else if (file==JBXL_TEXTURE_TIFF) memcpy(_GraphicFileExtension, ".tiff", 5);
    else if (file==JBXL_TEXTURE_PNG)  memcpy(_GraphicFileExtension, ".png",  4);
    else if (file==JBXL_TEXTURE_TGA)  memcpy(_GraphicFileExtension, ".tga",  4);
    else if (file==JBXL_TEXTURE_JP2K) memcpy(_GraphicFileExtension, ".jp2",  4);
    else if (file==JBXL_TEXTURE_RAS)  memcpy(_GraphicFileExtension, ".ras",  4);

    return _GraphicFileExtension;
}



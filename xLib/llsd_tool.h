#ifndef  __JBXL_LLSD_TOOL_H_
#define  __JBXL_LLSD_TOOL_H_

/**
@brief   LLSD のバイナリ形式・XML 形式を扱う関数と，データの検査用の型の宣言（サブセット版）
@file    llsd_tool.h
@author  Fumi.Iseki (C)
@sa https://wiki.secondlife.com/wiki/LLSD
@sa https://polaris.star-dust.jp/pukiwiki/?LLSD
*/ 

#include "xtools.h"
#include "txml.h"
#include "jbxl_state.h"

#ifndef  DISABLE_ZLIB
    #include "gz_tool.h"

    // llsd_bin_get_block_data() で解凍する llmesh の 1ブロックの最大サイズ（Byte）．超えた場合は解凍を中止する．
    // 1つの LOD は最大 8面で，1面は最大 65536頂点（1頂点は座標，法線，UV，重みで最大 28Byte）なので，頂点のデータは約 15MB になる．
    // インデックスの分も含めて十分な大きさにしてある．変更する場合はコンパイル時に，キャストを含まない整数で定義する．
    #ifndef  LLMESH_BLOCK_MAX_SIZE
        #define  LLMESH_BLOCK_MAX_SIZE   (256*1024*1024)
    #endif
    #if LLMESH_BLOCK_MAX_SIZE<=0 || LLMESH_BLOCK_MAX_SIZE>2147483647-16
        #error "LLMESH_BLOCK_MAX_SIZE must be between 1 and GZ_DECODE_LIMIT_MAX"
    #endif

    // llsd_bin_get_block_data() で XML に変換する llmesh の 1ブロックの，LLSD の値とキーの数の上限．超えた場合は変換しない．
    // map，array，スカラーの値をそれぞれ 1，map のキーを 1 と数える．XML では，文字列とバイナリの中身を除いて，1つが約 320Byte になる
    // （x64）．総メモリ使用量の厳密な上限ではない．文字列とバイナリの大きさは LLMESH_BLOCK_MAX_SIZE で制限される．
    #ifndef  LLMESH_BLOCK_MAX_VALUES
        #define  LLMESH_BLOCK_MAX_VALUES   100000
    #endif
    #if LLMESH_BLOCK_MAX_VALUES<1 || LLMESH_BLOCK_MAX_VALUES>2147483647
        #error "LLMESH_BLOCK_MAX_VALUES must be between 1 and INT_MAX"
    #endif
#endif


// llsd
#define  LLSD_MAKER_UNDEF       '!'
#define  LLSD_MAKER_TRUE        '1'
#define  LLSD_MAKER_FALSE       '0'
#define  LLSD_MAKER_INT         'i'     ///< 4Byte, need ntohl()
#define  LLSD_MAKER_REAL        'r'     ///< 8Byte, need ntohull()
#define  LLSD_MAKER_UUID        'u'     ///< 16Byte
#define  LLSD_MAKER_BIN         'b'     ///< + ntohl(binary.length) + binary
#define  LLSD_MAKER_STR         's'     ///< + ntohl(string.length) + string
#define  LLSD_MAKER_URI         'l'     ///< + ntohl(uri.length) + uri
#define  LLSD_MAKER_KEY         'k'     ///< + ntohl(key.length) + string 
#define  LLSD_MAKER_DATE        'd'     ///< + ntohull(seconds_since_epoch)
#define  LLSD_MAKER_ARRAY       '['     ///< '[' + ntohl(element.number) + (child0, child1, ...) + ']' 
#define  LLSD_MAKER_ARRAY_END   ']'     // 
#define  LLSD_MAKER_MAP         '{'     ///< '{' + htonl(element.number) + ((key0, value0), (key1, value1), ...)+ '}' 
#define  LLSD_MAKER_MAP_END     '}'     // 


///< *ptr はマーカーの次のデータを指すポインタ．ポインタは次に進む．
Buffer  llsd_bin_get_str (uByte** ptr);
int     llsd_bin_get_int (uByte** ptr);
double  llsd_bin_get_real(uByte** ptr);
Buffer  llsd_bin_get_uuid(uByte** ptr);
Buffer  llsd_bin_get_bin (uByte** ptr);
unsigned long long int llsd_bin_get_date(uByte** ptr);  // 64bit

#define llsd_bin_get_key(p)     llsd_bin_get_str((p))   
#define llsd_bin_get_uri(p)     llsd_bin_get_str((p))   
#define llsd_bin_get_map(p)     llsd_bin_get_int((p))   ///< 要素数を返す．
#define llsd_bin_get_array(p)   llsd_bin_get_int((p))   ///< 要素数を返す．

int     llsd_bin_get_length(uByte* ptr, int sz);
tXML*   llsd_bin_parse(uByte* ptr, int sz);
tXML*   llsd_bin_main_parse(tXML* xml, uByte* ptr, int sz);

#ifndef  DISABLE_ZLIB
tXML*   llsd_bin_get_block_data (uByte* buf, int sz, const char* key);
uWord*  llsd_bin_get_skin_weight(uByte* buf, int sz, int vertex_num, int* joints_num);
#endif

// for Sihgle Data
int     llsd_xml_contain_key(tXML* xml, const char* key);
int     llsd_xml_get_content_int (tXML* xml, const char* key, const char* item);
double  llsd_xml_get_content_real(tXML* xml, const char* key, const char* item);
Buffer  llsd_xml_get_content_str (tXML* xml, const char* key, const char* item);
Buffer  llsd_xml_get_content_bin (tXML* xml, const char* key, const char* item);



// 厳密な検査（llsd_bin_check(), llsd_xml_check()）
#define  LLSD_CHECK_FINITE_REAL     0x01    ///< real の NaN/Inf を拒否する
#define  LLSD_CHECK_NO_NUL          0x02    ///< key，string，uri の埋め込み NUL を拒否する
#define  LLSD_CHECK_UNIQUE_KEY      0x04    ///< map の重複キーを拒否する
#define  LLSD_CHECK_WHOLE           0x08    ///< 値の後のデータを拒否する（バイナリ）

#define  LLSD_CHECK_DEFAULT_DEPTH   32      ///< 入れ子の深さの既定の上限
#define  LLSD_CHECK_MAX_DEPTH       256     ///< 指定できる入れ子の深さの上限

#define  LLSD_CHECK_EV_VALUE        1       ///< スカラーの値
#define  LLSD_CHECK_EV_MAP          2       ///< map の開始
#define  LLSD_CHECK_EV_ARRAY        3       ///< array の開始
#define  LLSD_CHECK_EV_END          4       ///< map/array の終了

#define  LLSD_CHECK_MSG_CALLBACK    "rejected by the callback"     ///< コールバックが負数を返した場合の LLSDBinChecker::error

typedef struct _llsd_check_event {
    int     event;          ///< LLSD_CHECK_EV_*
    int     depth;          ///< 入れ子の深さ（ルートの値が 0）
    uByte   marker;         ///< 値のマーカー（LLSD_MAKER_*．END の場合は対応する開始のマーカー）
    const uByte* key;       ///< map の要素の値ならそのキー（'\0' で終端していない）．それ以外は NULL
    int     key_len;        ///< key の長さ
    const uByte* data;      ///< VALUE: 値のデータ（マーカーと長さを除く．int/real/date はネットワークバイトオーダ）．それ以外は NULL
    int     data_len;       ///< VALUE: data の長さ．MAP/ARRAY: 要素数．END: 0
} LLSDCheckEvent;

typedef struct _llsd_bin_checker {
    int     flags;          ///< LLSD_CHECK_*
    int     max_depth;      ///< 入れ子の深さの上限（既定 LLSD_CHECK_DEFAULT_DEPTH）
    int   (*callback)(const LLSDCheckEvent* ev, void* ctx);     ///< 負数を返すと検査を中止する．NULL 可
    void*   ctx;
    // 結果
    int     used;           ///< 消費したバイト数（成功時）
    int     error_pos;      ///< エラーの位置（失敗時）
    const char* error;      ///< エラーの理由（失敗時．静的な文字列）
    int     canceled;       ///< コールバックが負数を返して中止した場合は TRUE（error は LLSD_CHECK_MSG_CALLBACK）
} LLSDBinChecker;

void    llsd_bin_init_checker(LLSDBinChecker* chk, int flags);              ///< llsd_bin_check() の設定を初期化する
int     llsd_bin_check(const uByte* buf, int sz, LLSDBinChecker* chk);      ///< バイナリ LLSD の先頭の値を厳密に検査する

int     llsd_xml_leaf_text(tXML* node, Buffer* text);                       ///< LLSD XML のスカラー要素の内容（前後の空白を除く）
int     llsd_xml_check(tXML* node, int flags, int max_depth);               ///< LLSD XML の値の要素の形式を検査する
tXML*   llsd_xml_get_root(tXML* xml, const char* name);                     ///< LLSD XML のルートの値の要素
tXML*   llsd_xml_map_value(tXML* map, const char* key);                     ///< LLSD XML の map の直下のキーの値


#endif      // __JBXL_LLSD_TOOL_H_


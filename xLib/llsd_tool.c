/**
@brief   LLSD のバイナリ形式・XML 形式のデータの解析と検査，LLMesh のブロックの取り出し（サブセット版）
@file
@author  Fumi.Iseki (C)
@sa https://wiki.secondlife.com/wiki/LLSD
@sa https://polaris.star-dust.jp/pukiwiki/?LLSD

バイナリ形式の LLSD を tXML のツリーに変換し，LLMesh のヘッダから指定したブロック (high_lod など) を展開して取り出す．
メッシュのスキンの重みの取り出しと，データの構造の検査も行う．全ての LLSD の仕様には対応していない．
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif

#include "llsd_tool.h"
#include <math.h>
#include <stdint.h>


///////////////////////////////////////////////////////////////////////////////////////////////////////////
// Binary LLSD
//

static uint32_t llsd_read_u32(const uByte* ptr)
{
    uint32_t value;
    memcpy(&value, ptr, sizeof(value));
    return ntohl(value);
}


static unsigned long long llsd_read_u64(const uByte* ptr)
{
    unsigned long long value;
    memcpy(&value, ptr, sizeof(value));
    return ntohull(value);
}


/**
@brief ストリングマーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_STR ('s') の次のデータを指すポインタ

@return 取り出した文字列．要 free_Buffer()．失敗した場合は buf==NULL
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
Buffer  llsd_bin_get_str(uByte** ptr)
{
    if (ptr==NULL || *ptr==NULL) return init_Buffer();
    int size = (int)llsd_read_u32(*ptr);
    if (size<0) return init_Buffer();
    (*ptr) += 4;
    Buffer result = set_Buffer(*ptr, size);
    (*ptr) += size;
    return result;
}


/**
@brief 整数マーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_INT ('i') の次のデータを指すポインタ

@return 整数の値．ptr が NULL の場合は 0
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
int  llsd_bin_get_int(uByte** ptr)
{
    if (ptr==NULL) return 0;

    int value = (int)llsd_read_u32(*ptr);
    (*ptr) += 4;

    return value;
}


/**
@brief デイトマーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_DATE ('d') の次のデータを指すポインタ

@return 8バイトの値（ビッグエンディアンの 64bit 整数として読んだもの）．ptr が NULL の場合は 0
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
unsigned long long int llsd_bin_get_date(uByte** ptr)
{
    if (ptr==NULL) return 0ULL;

    unsigned long long int value = llsd_read_u64(*ptr);
    (*ptr) += 8;

    return value;
}


/**
@brief 実数マーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_REAL ('r') の次のデータを指すポインタ

@return 実数の値．NaN の場合と，ptr が NULL の場合は 0.0
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
double  llsd_bin_get_real(uByte** ptr)
{
    if (ptr==NULL) return 0.0;

    unsigned long long bits = llsd_read_u64(*ptr);
    double value;
    memcpy(&value, &bits, sizeof(value));
    if (isnan(value)) value = 0.0;

    (*ptr) += 8;

    return value;
}


/**
@brief UUIDマーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_UUID ('u') の次のデータを指すポインタ

@return 16バイトの UUID．要 free_Buffer()．失敗した場合は buf==NULL
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
Buffer  llsd_bin_get_uuid(uByte** ptr)
{
    Buffer buf = init_Buffer();

    if (ptr==NULL) return buf;

    char* str = (char*)malloc(16);
    if (str!=NULL) {
        memcpy(str, *ptr, 16);
        buf = set_Buffer(str, 16);
        free(str);
    }
    (*ptr) += 16;

    return buf;
}


/**
@brief バイナリマーカーの要素を返す．ポインタは次に進む．

@param *ptr LLSD_MAKER_BIN ('b') の次のデータを指すポインタ

@return 取り出したデータ．要 free_Buffer()．失敗した場合は buf==NULL
@attention 残りのデータの長さは渡せないので，検査もしない．この値を含む LLSD の値全体を，先頭のマーカーから正しい大きさと共に
llsd_bin_get_length() か llsd_bin_check() で検証し，その後に変更していない範囲だけで使うこと．
*/
Buffer  llsd_bin_get_bin(uByte** ptr)
{
    return llsd_bin_get_str(ptr);
}


/**
int  llsd_bin_get_length(uByte* ptr, int sz)

データの長さとフォーマットを検証する．

@param   ptr  　データへのポインタ
@param   sz     データのファイルサイズ
@retval  解析したヘッダサイズ．
*/
int  llsd_bin_get_length(uByte* ptr, int sz)
{
    if (ptr==NULL || sz<=0) return 0;

    unsigned char expected[128];
    size_t depth = 0;
    int pos = 0;
    while (pos<sz) {
        unsigned char marker = ptr[pos++];
        int size = 0;
        switch (marker) {
        case LLSD_MAKER_MAP:
        case LLSD_MAKER_ARRAY:
            if (depth==sizeof(expected) || sz-pos<4) return 0;
            expected[depth++] = marker==LLSD_MAKER_MAP ? LLSD_MAKER_MAP_END : LLSD_MAKER_ARRAY_END;
            size = 4;
            break;
        case LLSD_MAKER_MAP_END:
        case LLSD_MAKER_ARRAY_END:
            if (depth==0 || expected[--depth]!=marker) return 0;
            break;
        case LLSD_MAKER_BIN:
        case LLSD_MAKER_STR:
        case LLSD_MAKER_URI:
        case LLSD_MAKER_KEY: {
            if (sz-pos<4) return 0;
            uint32_t count = llsd_read_u32(ptr+pos);
            pos += 4;
            if (count>(uint32_t)(sz-pos)) return 0;
            size = (int)count;
            break;
        }
        case LLSD_MAKER_INT: size = 4; break;
        case LLSD_MAKER_REAL:
        case LLSD_MAKER_DATE: size = 8; break;
        case LLSD_MAKER_UUID: size = 16; break;
        case LLSD_MAKER_UNDEF:
        case LLSD_MAKER_TRUE:
        case LLSD_MAKER_FALSE: break;
        default: return 0;
        }
        if (size>sz-pos) return 0;
        pos += size;
        if (depth==0) return pos;
    }
    return 0;
}



//////////////////////////////////////////////////////////////////////////////////////////////////////
// Binary LLSD Parser
//

/**
@brief  LLSDヘッダ のバイナリデータを tXMLのデータに格納する．ボディについては別途処理する．

@param  ptr  LLSDのバイナリデータへのポインタ
@param  sz   データのサイズ

@return XMLデータを格納した tXMLのアンカーへのポインタ．
@return エラーの場合，next以下のノードにはエラーを起こす直前までの内容が保存される
@retval 0以下 エラーを起こした場合 stateに JBXL_XML_PARSED以外の値（負数）が入る．
*/
tXML*  llsd_bin_parse(uByte* ptr, int sz)
{
    tXML* xml;
    tXML* node;

    xml = new_xml_node();                   // アンカー
    if (xml==NULL) return NULL;
    xml->ldat.id = XML_ANCHOR_NODE;

    // パース
    node = llsd_bin_main_parse(xml, ptr, sz);
    if (node->state<0) {
        xml->state = node->state;
        return xml;
    }

    // 元に戻ったか？
    if (xml==node) {
        xml->state = JBXL_XML_PARSED;
    }
    else {
        xml->state = JBXL_XML_NOT_CLOSED;
    }

    // XML rootの数
    if (xml->next!=NULL) {
        int n = 0;
        node = xml->next;
        while(node!=NULL) {
            if (node->ldat.id==XML_NAME_NODE) n++;
            node = node->ysis;
        }
        if (n!=1) xml->state = JBXL_XML_MULTI_ROOT;
    }
    else xml->state = JBXL_XML_DEFAULT_STATE;

    return xml;
}


/**
@brief  LLSD のバイナリデータをパースするメイン関数．

@param  xml  XMLデータを格納するツリー構造体の先頭へのポインタ．
@param  ptr  LLSDのバイナリデータへのポインタ
@param  sz   データのサイズ

@return 最後に処理したノードへのポインタ．ppがNULLの場合は xml, xmlが NULLの場合は NULLが返る．
@retval 負数 @b state エラーの場合は stateに 負数の値が入る．
*/
tXML*  llsd_bin_main_parse(tXML* xml, uByte* ptr, int sz)
{
    if (xml==NULL) return NULL;
    sz = llsd_bin_get_length(ptr, sz);
    if (sz==0) {
        xml->state = JBXL_XML_PARSE_ERROR;
        return xml;
    }

    tXML* root = xml;
    tXML* snode = xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 0, "llsd", NULL, NULL, 0);

    if (snode==NULL) {
        root->state = JBXL_MALLOC_ERROR;
        return root;
    }

    uByte* end = ptr + sz;
    while (ptr<end  && !(xml==snode && *ptr!=LLSD_MAKER_MAP && *ptr!=LLSD_MAKER_ARRAY)) {
        //
        if (*ptr==LLSD_MAKER_MAP) {
            //PRINT_MESG("LLSD_MAKER_MAP\n");
            ptr++;
            int num = llsd_bin_get_map(&ptr);
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, num, "map", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_OPENED;
        }
        //
        else if (*ptr==LLSD_MAKER_ARRAY) {
            //PRINT_MESG("LLSD_MAKER_ARRAY\n");
            ptr++;
            int num = llsd_bin_get_map(&ptr);
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, num, "array", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_OPENED;
        }
        //
        else if (*ptr==LLSD_MAKER_MAP_END) {
            //PRINT_MESG("LLSD_MAKER_MAP_END\n");
            ptr++;
            if (xml->state==JBXL_XML_NODE_OPENED) {
                xml->state = JBXL_XML_NODE_CLOSED;
                xml = xml->prev;
            }
        }
        //
        else if (*ptr==LLSD_MAKER_ARRAY_END) {
            //PRINT_MESG("LLSD_MAKER_ARRAY_END)\n");
            ptr++;
            if (xml->state==JBXL_XML_NODE_OPENED) {
                xml->state = JBXL_XML_NODE_CLOSED;
                xml = xml->prev;
            }
        }
        //
        else if (*ptr==LLSD_MAKER_KEY) {
            //PRINT_MESG("LLSD_MAKER_KEY\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "key", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            Buffer key = llsd_bin_get_key(&ptr);
            if (key.buf==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, (char*)key.buf, NULL, NULL, 0);
            free_Buffer(&key);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_STR) {
            //PRINT_MESG("LLSD_MAKER_STR\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "string", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            Buffer str = llsd_bin_get_str(&ptr);
            if (str.buf==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, (char*)str.buf, NULL, NULL, 0);
            free_Buffer(&str);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_UUID) {
            //PRINT_MESG("LLSD_MAKER_UUID\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "uuid", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            Buffer uuid = llsd_bin_get_uuid(&ptr);
            if (uuid.buf==NULL) goto allocation_failed;
            char* guid = (char*)uuid2guid(uuid.buf);
            free_Buffer(&uuid);
            if (guid==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, guid, NULL, NULL, 0);
            free(guid);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_URI) {
            //PRINT_MESG("LLSD_MAKER_URI\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "uri", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            Buffer str = llsd_bin_get_uri(&ptr);
            if (str.buf==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, (char*)str.buf, NULL, NULL, 0);
            free_Buffer(&str);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_INT) {
            //PRINT_MESG("LLSD_MAKER_INT\n");
            ptr++;
            int val = llsd_bin_get_int(&ptr);
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "integer", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            char* str = itostr_ts(val);
            if (str==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, str, NULL, NULL, 0);
            freeNull(str);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_DATE) {
            //PRINT_MESG("LLSD_MAKER_DATE\n");
            ptr++;
            unsigned long long int val = llsd_bin_get_date(&ptr);
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "date", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            char* str = ulltostr_ts(val);
            if (str==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, str, NULL, NULL, 0);
            freeNull(str);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_REAL) {
            //PRINT_MESG("LLSD_MAKER_REAL\n");
            ptr++;
            double val = llsd_bin_get_real(&ptr);
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "real", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            char* str = dtostr_ts(val);
            if (str==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, str, NULL, NULL, 0);
            freeNull(str);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_BIN) {
            //PRINT_MESG("LLSD_MAKER_BUN\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "binary", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            Buffer bin = llsd_bin_get_bin(&ptr);
            if (bin.buf==NULL) goto allocation_failed;
            if (bin.vldsz==0) {
                // 長さ 0 の binary は正当な空の値．内容は空文字列にする（長さ 0 の string と同じ形）．
                // encode_base64_Buffer() は長さ 0 で空の Buffer（buf==NULL）を返すので，確保の失敗と区別してここで処理する．
                free_Buffer(&bin);
                xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, "", NULL, NULL, 0);
            }
            else {
                Buffer b64 = encode_base64_Buffer(bin);
                free_Buffer(&bin);
                if (b64.buf==NULL) goto allocation_failed;
                xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, (char*)b64.buf, NULL, NULL, 0);
                free_Buffer(&b64);
            }
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_TRUE) {
            //PRINT_MESG("LLSD_MAKER_TRUE\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "boolean", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, "true", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_FALSE) {
            //PRINT_MESG("LLSD_MAKER_FALSE\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 1, "boolean", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml = add_tTree_node_bystr(xml, XML_CONTENT_NODE, 0, "false", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        //
        else if (*ptr==LLSD_MAKER_UNDEF) {
            //PRINT_MESG("LLSD_MAKER_UNDEF\n");
            ptr++;
            xml = add_tTree_node_bystr(xml, XML_NAME_NODE, 0, "undef", NULL, NULL, 0);
            if (xml==NULL) goto allocation_failed;
            xml->state = JBXL_XML_NODE_CLOSED;
            xml = xml->prev;
        }
        else {
            PRINT_MESG("WARNING: llsd_bin_main_parse: unknown marker: %c (%04x)\n", *ptr, *ptr);
            ptr++;
        }
    }

    //
    if (snode==xml) xml->state = JBXL_XML_NODE_CLOSED;
    else            xml->state = JBXL_XML_NOT_CLOSED;

    xml = xml->prev;

    return xml;

allocation_failed:
    root->state = JBXL_MALLOC_ERROR;
    return root;
}


#ifndef  DISABLE_ZLIB


/**
llmesh のヘッダから，ブロックの位置と長さを取り出すためのデータ
*/
typedef struct _llmesh_block
{
    const char* key;            ///< ブロックのキー
    int  found;                 ///< キーが見つかった
    int  inside;                ///< キーの map の中を処理している
    int  offset;                ///< ヘッダの直後からの位置．-1 は未設定
    int  size;                  ///< 圧縮データの長さ．-1 は未設定
} llmesh_block;


static int  _llmesh_same_key(const LLSDCheckEvent* ev, const char* key)
{
    return ev->key!=NULL && strlen(key)==(size_t)ev->key_len && !memcmp(ev->key, key, (size_t)ev->key_len);
}


/**
llsd_bin_check() のコールバック．{ key: { "offset": integer, "size": integer } } を探す．
key，offset，size が重複している場合や，型が違う場合は，どのデータを指すのか決められないのでエラーにする．他のキーの値は調べない．
*/
static int  _llmesh_header_event(const LLSDCheckEvent* ev, void* ctx)
{
    llmesh_block* blk = (llmesh_block*)ctx;

    if (ev->event==LLSD_CHECK_EV_END) {
        if (ev->depth==1) blk->inside = FALSE;
    }
    else if (ev->depth==1 && _llmesh_same_key(ev, blk->key)) {
        if (blk->found || ev->event!=LLSD_CHECK_EV_MAP) return JBXL_ERROR;
        blk->found = blk->inside = TRUE;
    }
    else if (ev->depth==2 && blk->inside) {
        int  val;
        int* pos = NULL;
        if      (_llmesh_same_key(ev, "offset")) pos = &blk->offset;
        else if (_llmesh_same_key(ev, "size"))   pos = &blk->size;
        if (pos==NULL) return JBXL_NORMAL;

        if (*pos>=0 || ev->event!=LLSD_CHECK_EV_VALUE || ev->marker!=LLSD_MAKER_INT) return JBXL_ERROR;
        val = (int)llsd_read_u32(ev->data);
        if (val<0) return JBXL_ERROR;
        *pos = val;
    }
    return JBXL_NORMAL;
}


/**
llsd_bin_check() のコールバック．値とキーの数が残り（*ctx）を超えたら中止する．
*/
static int  _llmesh_count_event(const LLSDCheckEvent* ev, void* ctx)
{
    int* rest = (int*)ctx;
    int  num  = ev->key!=NULL ? 2 : 1;

    if (ev->event==LLSD_CHECK_EV_END) return JBXL_NORMAL;
    if (*rest<num) return JBXL_ERROR;
    *rest -= num;
    return JBXL_NORMAL;
}


/**
tXML*  llsd_bin_get_block_data(uByte* buf, int sz, const char* key)

llmeshファイルのヘッダ部分の keyを参照し，圧縮されたボディデータから該当ブロックデータを取り出してXML形式に変換する．

ヘッダとブロックは，変換する前に llsd_bin_check() で検査する．array/map の宣言された要素数と実際の要素数が違うもの，
途中で切れているもの，key やその offset/size が重複しているもの，解凍したブロックの LLSD の後に余分なデータがあるもの，ルートが map でも array でもないものは受け付けない．

@param buf  llmeshファイルのヘッダ部分のバイナリデータ
@param sz   buf のサイズ
@param key  取り出すブロックデータのキー．Ex.) "hight_lod", "medium_lod", "low_lod", "lowest_lod", "physics_convex", "skin", etc...
@sa https://wiki.secondlife.com/wiki/LLSD

@return  指定された keyのデータの XML形式．
@return  NULL: key が無い，位置や長さが buf に収まらない，圧縮データが壊れている，解凍後のサイズが LLMESH_BLOCK_MAX_SIZE を超える，
         値とキーの数が LLMESH_BLOCK_MAX_VALUES を超える，
         ヘッダまたはブロックが LLSD として正しくない，またはメモリ不足．

@attention 変換した XML の大きさは，解凍後のサイズと，値とキーの数で間接的に制限している．
*/
tXML*  llsd_bin_get_block_data(uByte* buf, int sz, const char* key)
{
    LLSDBinChecker chk;
    llmesh_block   blk;

    if (buf==NULL || sz<=0 || key==NULL) return NULL;

    // ヘッダ．後に圧縮データが続く
    memset(&blk, 0, sizeof(blk));
    blk.key    = key;
    blk.offset = blk.size = -1;
    llsd_bin_init_checker(&chk, 0);
    chk.max_depth = 128;                // llsd_bin_get_length() と同じ
    chk.callback  = _llmesh_header_event;
    chk.ctx       = &blk;
    if (*buf!=LLSD_MAKER_MAP || llsd_bin_check(buf, sz, &chk)!=JBXL_NORMAL) {
        PRINT_MESG("ERROR: llsd_bin_get_block_data: invalid header (%s)\n", chk.error!=NULL ? chk.error : "not a map");
        return NULL;
    }
    int hdsz = chk.used;
    if (blk.offset<0 || blk.size<=0 || blk.offset>sz-hdsz || blk.size>sz-hdsz-blk.offset) return NULL;

    //
    Buffer enc = set_Buffer(buf+hdsz+blk.offset, blk.size);
    Buffer dec = gz_decode_data_limit(enc, (size_t)LLMESH_BLOCK_MAX_SIZE);      // 失敗した場合は dec.buf==NULL
    free_Buffer(&enc);
    if (dec.buf==NULL) {
        PRINT_MESG("ERROR: llsd_bin_get_block_data: cannot decode the block [%s] (%d)\n", key, dec.state);
        return NULL;
    }

    // ブロック．全体で 1つの map または array
    int rest = LLMESH_BLOCK_MAX_VALUES;
    llsd_bin_init_checker(&chk, LLSD_CHECK_WHOLE);
    chk.max_depth = 128;
    chk.callback  = _llmesh_count_event;
    chk.ctx       = &rest;
    if (dec.vldsz<=0 || (*dec.buf!=LLSD_MAKER_MAP && *dec.buf!=LLSD_MAKER_ARRAY) || llsd_bin_check(dec.buf, dec.vldsz, &chk)!=JBXL_NORMAL) {
        PRINT_MESG("ERROR: llsd_bin_get_block_data: invalid data in the block [%s] (%s)\n", key, chk.error!=NULL ? chk.error : "not a map or an array");
        free_Buffer(&dec);
        return NULL;
    }

    tXML* xml = llsd_bin_parse(dec.buf, dec.vldsz);
    free_Buffer(&dec);
    if (xml!=NULL && xml->state!=JBXL_XML_PARSED) del_all_xml(&xml);            // 途中までの結果は返さない

    return xml;
}


/**
uWord*  llsd_bin_get_skin_weight(uByte* buf, int sz, int vertex_num, int* joints_num)

llmesh の LODデータから weight データを抜き出して，uWord の 2次元配列に格納する．

@param  buf : weightデータが格納されたバイナリデータ．
@param  sz  : buf のサイズ．
@param  vertex_num : 対応する頂点の数．
@param[out] joints_num : joint の総数．失敗した場合は 0．NULL を指定しても良い．

@return 2Byte の Weightデータ．weight[頂点番号*(*joints_num) + joint番号]．要 free()
@n      NULL : 引数が不正（buf==NULL, sz<=0, vertex_num<=0），データの長さと頂点の数が合わない
               （データが途中で切れている場合を含む），またはメモリ不足．*joints_num は 0 になる．
*/
uWord*  llsd_bin_get_skin_weight(uByte* buf, int sz, int vertex_num, int* joints_num)
{
    if (joints_num!=NULL) *joints_num = 0;
    if (buf==NULL || sz<=0 || vertex_num<=0) return NULL;

    int max_joints = 4;     // 一つの頂点が持つ重み情報の数の最大値（対象Jointの最大数）

    int jnum   = 0;         // Jointの数
    int vertex = 0;         // 頂点の数
    int invrtx = 0;         // 一個の Jointに対する重みデータの数
    int pos    = 0;         // 処理中のデータの位置
    //
    // joint の数を数える and データの整合性をチェック．
    while (pos < sz && vertex < vertex_num) {
        uByte joint = *(buf + pos);
        pos++;
        //
        if (joint==0xff) {
            invrtx = 0;
            vertex++;
        }
        else {
            if ((int)joint>jnum) jnum = (int)joint;
            invrtx++;
            if (sz-pos<2) {         // 途中で切れている
                pos = -1;
                break;
            }
            pos += 2;
            if (invrtx%max_joints==0) {
                invrtx = 0;
                vertex++;
            }
        }
    }
    jnum = jnum + 1;    // Jointの数

    // 長さが合わない場合（weight データが途中で切れている場合を含む）は，2回目の走査で buf の外を読まないようにここで止める．
    if (pos!=sz || vertex!=vertex_num) {
        PRINT_MESG("ERROR: llsd_bin_get_skin_weight: missmatch length %d != %d or %d != %d\n", pos, sz, vertex, vertex_num);
        return NULL;
    }
    DEBUG_MODE {
        PRINT_MESG("llsd_bin_get_skin_weight: joints_num = %d\n", jnum);
    }

    if ((size_t)vertex_num > SIZE_MAX/sizeof(uWord)/(size_t)jnum) {
        PRINT_MESG("ERROR: llsd_bin_get_skin_weight: too large data (%d x %d)\n", jnum, vertex_num);
        return NULL;
    }
    size_t len = sizeof(uWord)*(size_t)jnum*(size_t)vertex_num;
    uWord* weight = (uWord*)malloc(len);
    if (weight==NULL) {
        PRINT_MESG("ERROR: llsd_bin_get_skin_weight: no more memory (%lu)\n", (unsigned long)len);
        return NULL;
    }
    memset(weight, 0, len);

    invrtx = 0;
    vertex = 0;
    pos    = 0;
    //
    while (pos < sz && vertex < vertex_num) {
        uByte joint = *(buf + pos);
        pos++;
        //
        if (joint==0xff) {
            invrtx = 0;
            vertex++;
        }
        else {
            invrtx++;
            //int value = (int)*(uWord*)(buf + pos);
            int value = *(uByte*)(buf + pos) + *(uByte*)(buf + pos + 1)*256;
            weight[(size_t)vertex*jnum + (int)joint] = value;
            pos += 2;
            if (invrtx%max_joints==0) {
                invrtx = 0;
                vertex++;
            }
        }
    }

    if (pos!=sz || vertex!=vertex_num) {
        PRINT_MESG("ERROR: llsd_bin_get_skin_weight: missmatch length %d != %d\n", vertex, vertex_num);
        free(weight);
        weight = NULL;
        jnum = 0;
    }

    if (joints_num!=NULL) *joints_num = jnum;
    return weight;
}


#endif



///////////////////////////////////////////////////////////////////////////////////////////////////////////
// XML LLSD of Single Data
//

/**
LLSD XML の最上位の map に，キー key があるかどうかを調べる．あれば TRUE．

@param  xml  LLSD の XML
@param  key  探すキー
@retval TRUE   ある
@retval FALSE  無い，または引数が NULL
*/
int  llsd_xml_contain_key(tXML* xml, const char* key)
{
    if (xml==NULL || key==NULL) return FALSE;

    Buffer buf = make_Buffer_bystr("<llsd><map><key>");
    cat_s2Buffer(key, &buf);
    cat_s2Buffer("</key>", &buf);

    tXML* node = get_xml_node_bystr(xml, (char*)buf.buf);
    free_Buffer(&buf);

    if (node!=NULL) return TRUE;
    return FALSE;
}


/**
int  llsd_xml_get_content_int(tXML* xml, const char* key, const char* item)

LLSD XML の最上位の map にある，キー key の map から，キー item の integer の値を得る．

@param  xml   LLSD XML
@param  key   最上位の map のキー
@param  item  key の値（map）の中のキー
@return 値．引数が NULL の場合と，見つからない場合は 0（値の 0 と区別できない）．
*/
int  llsd_xml_get_content_int(tXML* xml, const char* key, const char* item)
{
    if (xml==NULL || key==NULL || item==NULL) return 0;

    Buffer buf = make_Buffer_bystr("<llsd><map><key>");
    cat_s2Buffer(key, &buf);
    cat_s2Buffer("</key><map><key>", &buf);
    cat_s2Buffer(item, &buf);
    cat_s2Buffer("</key><integer>", &buf);

    int ret = get_xml_int_content_bystr(xml, (char*)buf.buf);
    free_Buffer(&buf);

    return ret;
}


/**
double  llsd_xml_get_content_real(tXML* xml, const char* key, const char* item)

LLSD XML の最上位の map にある，キー key の map から，キー item の real の値を得る．

@param  xml   LLSD XML
@param  key   最上位の map のキー
@param  item  key の値（map）の中のキー
@return 値．引数が NULL の場合と，見つからない場合は 0.0（値の 0.0 と区別できない）．
*/
double  llsd_xml_get_content_real(tXML* xml, const char* key, const char* item)
{
    if (xml==NULL || key==NULL || item==NULL) return 0.0;

    Buffer buf = make_Buffer_bystr("<llsd><map><key>");
    cat_s2Buffer(key, &buf);
    cat_s2Buffer("</key><map><key>", &buf);
    cat_s2Buffer(item, &buf);
    cat_s2Buffer("</key><real>", &buf);

    double ret = get_xml_double_content_bystr(xml, (char*)buf.buf);
    free_Buffer(&buf);

    return ret;
}


/**
Buffer  llsd_xml_get_content_str(tXML* xml, const char* key, const char* item)

LLSD XML の最上位の map にある，キー key の map から，キー item の string の値を得る．

@param  xml   LLSD XML
@param  key   最上位の map のキー
@param  item  key の値（map）の中のキー
@return 文字列．要 free_Buffer()
*/
Buffer  llsd_xml_get_content_str(tXML* xml, const char* key, const char* item)
{
    Buffer buf = init_Buffer();
    if (xml==NULL || key==NULL || item==NULL) return buf;

    buf = make_Buffer_bystr("<llsd><map><key>");
    cat_s2Buffer(key, &buf);
    cat_s2Buffer("</key><map><key>", &buf);
    cat_s2Buffer(item, &buf);
    cat_s2Buffer("</key><string>", &buf);

    char* ret = get_xml_char_content_bystr(xml, (char*)buf.buf);
    free_Buffer(&buf);
    buf = make_Buffer_bystr(ret);

    return buf;
}


/**
Buffer  llsd_xml_get_content_bin(tXML* xml, const char* key, const char* item)

LLSD XML の最上位の map にある，キー key の map から，キー item の binary の値（BASE64）を復号して得る．

@param  xml   LLSD XML
@param  key   最上位の map のキー
@param  item  key の値（map）の中のキー
@return 復号したデータ．要 free_Buffer()
*/
Buffer  llsd_xml_get_content_bin(tXML* xml, const char* key, const char* item)
{
    Buffer buf = init_Buffer();
    if (xml==NULL || key==NULL || item==NULL) return buf;

    buf = make_Buffer_bystr("<llsd><map><key>");
    cat_s2Buffer(key, &buf);
    cat_s2Buffer("</key><map><key>", &buf);
    cat_s2Buffer(item, &buf);
    cat_s2Buffer("</key><binary>", &buf);

    char* ret = get_xml_char_content_bystr(xml, (char*)buf.buf);
    free_Buffer(&buf);
    buf = make_Buffer_bystr(ret);

    Buffer bin = decode_base64_Buffer(buf);
    free_Buffer(&buf);

    return bin;
}




///////////////////////////////////////////////////////////////////////////////////////////////////////////
// 厳密な検査
//
//   llsd_bin_get_length() は先頭の値のデータ長を返す（後続にデータがあってもよい．LLMesh のヘッダ用）．
//   llsd_bin_check() は長さと境界，入れ子の深さ，型，宣言された要素数と実際の要素，終了マーカー，キーと値の組を検査し，
//   必要に応じて非有限の real，キー・文字列の埋め込み NUL，重複キー，後続データを拒否する．
//   llsd_bin_get_real() 等の既存の関数の動作は変更しない（NaN は 0.0 になる等）．
//

typedef struct {
    const uByte* ptr;
    int          len;
} _llsd_key_ref;


static int  _llsd_key_cmp(const void* a, const void* b)
{
    const _llsd_key_ref* ka = (const _llsd_key_ref*)a;
    const _llsd_key_ref* kb = (const _llsd_key_ref*)b;
    int n = (ka->len < kb->len) ? ka->len : kb->len;
    int c = (n>0) ? memcmp(ka->ptr, kb->ptr, (size_t)n) : 0;
    if (c!=0) return c;
    return (ka->len < kb->len) ? -1 : ((ka->len > kb->len) ? 1 : 0);
}


/// 長さ len の配列 keys に重複があるか（keys は並べ替える）
static int  _llsd_has_dup_key(_llsd_key_ref* keys, int len)
{
    if (len<2) return FALSE;
    qsort(keys, (size_t)len, sizeof(_llsd_key_ref), _llsd_key_cmp);
    int i;
    for (i=1; i<len; i++) {
        if (_llsd_key_cmp(&keys[i-1], &keys[i])==0) return TRUE;
    }
    return FALSE;
}


static int  _llsd_check_fail(LLSDBinChecker* chk, int ret, int pos, const char* why)
{
    chk->error = why;
    chk->error_pos = pos;
    return ret;
}


static int  _llsd_check_event(LLSDBinChecker* chk, int event, int depth, uByte marker, const uByte* key, int klen, const uByte* data, int dlen, int pos)
{
    if (chk->callback==NULL) return JBXL_NORMAL;
    LLSDCheckEvent ev;
    ev.event    = event;
    ev.depth    = depth;
    ev.marker   = marker;
    ev.key      = key;
    ev.key_len  = klen;
    ev.data     = data;
    ev.data_len = dlen;
    int ret = chk->callback(&ev, chk->ctx);
    if (ret<0) {
        chk->canceled = TRUE;       // 以後，重複キーの検査等で戻り値と理由を上書きしない
        return _llsd_check_fail(chk, ret, pos, LLSD_CHECK_MSG_CALLBACK);
    }
    return JBXL_NORMAL;
}


/// 符号付きの長さ（4Byte）を読む．負数または残りより長い場合は FALSE
static int  _llsd_check_len(const uByte* buf, int sz, int pos, int* len)
{
    if (sz - pos < 4) return FALSE;
    uint32_t u = llsd_read_u32(buf + pos);
    if (u>(uint32_t)INT_MAX) return FALSE;
    *len = (int)u;
    return TRUE;
}


/**
pos の位置の値を 1つ検査する．成功した場合は *next に次の位置を設定して JBXL_NORMAL を返す．
key は map の要素の値の場合のキー（それ以外は NULL）．
*/
static int  _llsd_check_value(const uByte* buf, int sz, int pos, int depth, const uByte* key, int klen, LLSDBinChecker* chk, int* next)
{
    if (depth>chk->max_depth) return _llsd_check_fail(chk, JBXL_ERROR, pos, "LLSD is too deep");
    if (pos>=sz) return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, "truncated LLSD");

    uByte c = buf[pos];
    int p = pos + 1;
    int n = 0;
    int ret;
    switch (c) {
      case LLSD_MAKER_UNDEF:
      case LLSD_MAKER_TRUE:
      case LLSD_MAKER_FALSE:
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_VALUE, depth, c, key, klen, buf + p, 0, pos);
        if (ret<0) return ret;
        *next = p;
        return JBXL_NORMAL;

      case LLSD_MAKER_INT:
      case LLSD_MAKER_REAL:
      case LLSD_MAKER_DATE:
      case LLSD_MAKER_UUID:
        n = (c==LLSD_MAKER_INT) ? 4 : ((c==LLSD_MAKER_UUID) ? 16 : 8);
        if (sz - p < n) {
            const char* why = (c==LLSD_MAKER_INT) ? "truncated LLSD integer" : (c==LLSD_MAKER_REAL) ? "truncated LLSD real" :
                              (c==LLSD_MAKER_DATE) ? "truncated LLSD date" : "truncated LLSD uuid";
            return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, why);
        }
        if (c==LLSD_MAKER_REAL && (chk->flags & LLSD_CHECK_FINITE_REAL)) {
            unsigned long long u = llsd_read_u64(buf + p);
            double d;
            memcpy(&d, &u, sizeof(d));
            if (!isfinite(d)) return _llsd_check_fail(chk, JBXL_ERROR, pos, "non-finite real (NaN or Inf) in LLSD");
        }
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_VALUE, depth, c, key, klen, buf + p, n, pos);
        if (ret<0) return ret;
        *next = p + n;
        return JBXL_NORMAL;

      case LLSD_MAKER_STR:
      case LLSD_MAKER_BIN:
      case LLSD_MAKER_URI:
        if (sz - p < 4) return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, "invalid LLSD string/binary length");
        if (!_llsd_check_len(buf, sz, p, &n)) return _llsd_check_fail(chk, JBXL_ERROR, pos, "invalid LLSD string/binary length");
        if (sz - (p + 4) < n) return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, "invalid LLSD string/binary length");
        if (c!=LLSD_MAKER_BIN && n>0 && (chk->flags & LLSD_CHECK_NO_NUL) && memchr(buf + p + 4, 0, (size_t)n)!=NULL) {
            return _llsd_check_fail(chk, JBXL_ERROR, pos, "embedded NUL in LLSD string");
        }
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_VALUE, depth, c, key, klen, buf + p + 4, n, pos);
        if (ret<0) return ret;
        *next = p + 4 + n;
        return JBXL_NORMAL;

      case LLSD_MAKER_ARRAY: {
        if (sz - p < 4) return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, "invalid LLSD array size");
        // 要素は 1バイト以上なので，要素数は残りのバイト数以下
        if (!_llsd_check_len(buf, sz, p, &n) || n>sz - (p + 4)) return _llsd_check_fail(chk, JBXL_ERROR, pos, "invalid LLSD array size");
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_ARRAY, depth, c, key, klen, NULL, n, pos);
        if (ret<0) return ret;
        p += 4;
        int i;
        for (i=0; i<n; i++) {
            ret = _llsd_check_value(buf, sz, p, depth + 1, NULL, 0, chk, &p);
            if (ret<0) return ret;
        }
        if (p>=sz) return _llsd_check_fail(chk, JBXL_INCOMPLETE, p, "invalid LLSD array end");
        if (buf[p]!=LLSD_MAKER_ARRAY_END) return _llsd_check_fail(chk, JBXL_ERROR, p, "invalid LLSD array end");
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_END, depth, c, key, klen, NULL, 0, p);
        if (ret<0) return ret;
        *next = p + 1;
        return JBXL_NORMAL;
      }

      case LLSD_MAKER_MAP: {
        if (sz - p < 4) return _llsd_check_fail(chk, JBXL_INCOMPLETE, pos, "invalid LLSD map size");
        // 要素は 1バイト以上なので，要素数は残りのバイト数以下（キーの作業領域は読んだ要素の数に応じて確保する）
        if (!_llsd_check_len(buf, sz, p, &n) || n>sz - (p + 4)) return _llsd_check_fail(chk, JBXL_ERROR, pos, "invalid LLSD map size");
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_MAP, depth, c, key, klen, NULL, n, pos);
        if (ret<0) return ret;
        p += 4;
        _llsd_key_ref* keys = NULL;
        int nkeys = 0, kcap = 0;
        int unique = ((chk->flags & LLSD_CHECK_UNIQUE_KEY) && n>1);
        int i;
        ret = JBXL_NORMAL;
        for (i=0; i<n; i++) {
            if (p>=sz || buf[p]!=LLSD_MAKER_KEY) { ret = _llsd_check_fail(chk, (p>=sz) ? JBXL_INCOMPLETE : JBXL_ERROR, p, "invalid LLSD map key"); break;}
            int kl = 0;
            if (sz - (p + 1) < 4) { ret = _llsd_check_fail(chk, JBXL_INCOMPLETE, p, "invalid LLSD map key length"); break;}
            if (!_llsd_check_len(buf, sz, p + 1, &kl)) { ret = _llsd_check_fail(chk, JBXL_ERROR, p, "invalid LLSD map key length"); break;}
            if (sz - (p + 5) < kl) { ret = _llsd_check_fail(chk, JBXL_INCOMPLETE, p, "invalid LLSD map key length"); break;}
            const uByte* kp = buf + p + 5;
            if (kl>0 && (chk->flags & LLSD_CHECK_NO_NUL) && memchr(kp, 0, (size_t)kl)!=NULL) {
                ret = _llsd_check_fail(chk, JBXL_ERROR, p, "embedded NUL in LLSD map key");
                break;
            }
            if (unique) {
                if (nkeys==kcap) {
                    int ncap = (kcap==0) ? 16 : ((kcap>n/2) ? n : kcap*2);
                    _llsd_key_ref* nk = (_llsd_key_ref*)realloc(keys, sizeof(_llsd_key_ref)*(size_t)ncap);
                    if (nk==NULL) { ret = _llsd_check_fail(chk, JBXL_MALLOC_ERROR, pos, "out of memory"); break;}
                    keys = nk;
                    kcap = ncap;
                }
                keys[nkeys].ptr = kp;
                keys[nkeys].len = kl;
                nkeys++;
            }
            p += 5 + kl;
            ret = _llsd_check_value(buf, sz, p, depth + 1, kp, kl, chk, &p);
            if (ret<0) break;
        }
        // 重複キーは，map の最後（エラーの場合はエラーの位置）までに読んだキーで判定する．
        // データの不正（JBXL_ERROR，JBXL_INCOMPLETE）より前に重複キーがあれば，重複キーを報告する（キーを読んだ時点で判定する
        // 場合と同じ結果）．コールバックによる中止（chk->canceled）とメモリの確保の失敗は上書きしない．
        if (ret!=JBXL_MALLOC_ERROR && !chk->canceled && nkeys>1 && _llsd_has_dup_key(keys, nkeys)) ret = _llsd_check_fail(chk, JBXL_ERROR, pos, "duplicate key in LLSD map");
        if (keys!=NULL) free(keys);
        if (ret<0) return ret;
        if (p>=sz) return _llsd_check_fail(chk, JBXL_INCOMPLETE, p, "invalid LLSD map end");
        if (buf[p]!=LLSD_MAKER_MAP_END) return _llsd_check_fail(chk, JBXL_ERROR, p, "invalid LLSD map end");
        ret = _llsd_check_event(chk, LLSD_CHECK_EV_END, depth, c, key, klen, NULL, 0, p);
        if (ret<0) return ret;
        *next = p + 1;
        return JBXL_NORMAL;
      }

      default:
        break;
    }
    return _llsd_check_fail(chk, JBXL_ERROR, pos, "unknown LLSD type");
}


/**
void  llsd_bin_init_checker(LLSDBinChecker* chk, int flags)

llsd_bin_check() の設定を初期化する．max_depth は LLSD_CHECK_DEFAULT_DEPTH，コールバックは NULL になる．

@param[out] chk    初期化する設定．NULL なら何もしない
@param      flags  検査の条件 (LLSD_CHECK_...) の組み合わせ
*/
void  llsd_bin_init_checker(LLSDBinChecker* chk, int flags)
{
    if (chk==NULL) return;
    memset(chk, 0, sizeof(LLSDBinChecker));
    chk->flags = flags;
    chk->max_depth = LLSD_CHECK_DEFAULT_DEPTH;
    chk->error = NULL;
    chk->error_pos = -1;
}


/**
int  llsd_bin_check(const uByte* buf, int sz, LLSDBinChecker* chk)

長さ sz のバイナリ LLSD（マーカーから始まる値．"<?llsd/binary?>" の行は含まない）の先頭の値 1つを厳密に検査する．

常に検査する項目: 長さと境界，入れ子の深さ（ルートの値が 0．chk->max_depth まで．上限 LLSD_CHECK_MAX_DEPTH），
型（未知のマーカーはエラー），string/binary/uri/key の長さ（負数はエラー），array/map の宣言された要素数と実際の要素，
終了マーカー（']'，'}'），map のキーと値の組．
chk->flags で選択する項目:
<ul>
<li>LLSD_CHECK_FINITE_REAL  real の NaN/Inf を拒否する（LLSD としては有効な値．用途による制限）．</li>
<li>LLSD_CHECK_NO_NUL       key，string，uri の埋め込み NUL を拒否する（binary は対象外）．</li>
<li>LLSD_CHECK_UNIQUE_KEY   map の重複キーを拒否する（map 毎に O(n log n)．作業領域は要素数に比例）．</li>
<li>LLSD_CHECK_WHOLE        値の後にデータがあれば拒否する（完全な単一の LLSD として読む場合）．指定しない場合は後続データを許す．</li>
</ul>

chk->callback が NULL でなければ，値（LLSD_CHECK_EV_VALUE），array/map の開始（LLSD_CHECK_EV_ARRAY/MAP），
終了（LLSD_CHECK_EV_END）毎に，データの順に呼ぶ．ev のポインタは buf の内部を指す（buf が有効な間だけ有効．'\0' で
終端していない）．値の型・長さ・NaN・NUL は，その値のイベントの前に検査する．
コールバックの契約:
<ul>
<li>コールバックが負数を返した場合は検査を中止し，その値を返す（chk->canceled = TRUE，chk->error = LLSD_CHECK_MSG_CALLBACK）．
  この戻り値と理由は，重複キーの検査等で上書きしない．中止した場合も確保した作業領域は解放する．</li>
<li>重複キーと map の終了マーカーは map の最後で検査するので，後で不正と判定される map の要素のイベントも呼ばれる
  （後続のデータの不正も同様）．コールバックで受け取った値は，llsd_bin_check() が JBXL_NORMAL を返すまで確定した情報と
  して使わないこと．</li>
<li>データの不正（JBXL_ERROR，JBXL_INCOMPLETE）の場合，同じ map の中でそれより前に重複キーがあれば，重複キーを報告する．</li>
</ul>

入れ子の深さは max_depth で制限し，処理量は sz に比例する（重複キーの検査を除く）．

@param  buf  データ．
@param  sz   データの長さ．
@param  chk  設定と結果．llsd_bin_init_checker() で初期化する．NULL の場合は flags==0 で検査する．
             結果: used（消費したバイト数．成功時），error（エラーの理由．静的な文字列），error_pos（エラーの位置）．
@retval JBXL_NORMAL        正しい．
@retval JBXL_ERROR         不正なデータ（又は LLSD_CHECK_* で拒否した）．
@retval JBXL_INCOMPLETE    データが途中で終わっている．
@retval JBXL_MALLOC_ERROR  メモリの確保に失敗した（重複キーの検査）．
@retval JBXL_ARGS_ERROR    不正な引数．
@retval その他の負数       コールバックの戻り値（JBXL_ERROR 等と同じ値の場合もある．chk->canceled で区別する）．
*/
int  llsd_bin_check(const uByte* buf, int sz, LLSDBinChecker* chk)
{
    LLSDBinChecker defchk;
    if (chk==NULL) {
        llsd_bin_init_checker(&defchk, 0);
        chk = &defchk;
    }
    chk->used = 0;
    chk->error = NULL;
    chk->error_pos = -1;
    chk->canceled = FALSE;
    if (buf==NULL || sz<=0) return _llsd_check_fail(chk, JBXL_ARGS_ERROR, 0, "no data");
    if (chk->max_depth<0) chk->max_depth = 0;
    if (chk->max_depth>LLSD_CHECK_MAX_DEPTH) chk->max_depth = LLSD_CHECK_MAX_DEPTH;

    int next = 0;
    int ret = _llsd_check_value(buf, sz, 0, 0, NULL, 0, chk, &next);
    if (ret<0) return ret;
    if ((chk->flags & LLSD_CHECK_WHOLE) && next!=sz) return _llsd_check_fail(chk, JBXL_ERROR, next, "extra data after the LLSD value");
    chk->used = next;
    return JBXL_NORMAL;
}



///////////////////////////////////////////////////////////////////////////////////////////////////////////
// XML LLSD の検査と検索
//

static int  _llsd_xml_is_space(unsigned char c)
{
    return (c==' ' || c=='\t' || c=='\r' || c=='\n');
}


/// 空白だけ（または空）の文字列か
static int  _llsd_xml_blank(const unsigned char* s)
{
    if (s==NULL) return TRUE;
    while (*s!='\0') {
        if (!_llsd_xml_is_space(*s)) return FALSE;
        s++;
    }
    return TRUE;
}


static int  _llsd_xml_is_node(tXML* node, const char* name)
{
    return (node!=NULL && node->ldat.id==XML_NAME_NODE && node->ldat.key.buf!=NULL && !strcmp((const char*)node->ldat.key.buf, name));
}


/// スカラー要素の内容ノードを連結する（コメントは除く）．trim が真なら前後の空白を除く
static int  _llsd_xml_text(tXML* node, Buffer* text, int trim)
{
    if (text!=NULL) *text = init_Buffer();
    if (node==NULL || node->ldat.id!=XML_NAME_NODE) return JBXL_ERROR;

    tXML* nd;
    for (nd=node->next; nd!=NULL; nd=nd->ysis) {
        if (nd->ldat.id!=XML_CONTENT_NODE && nd->ldat.id!=XML_COMMENT_NODE) return JBXL_ERROR;
    }
    if (text==NULL) return JBXL_NORMAL;

    Buffer buf = make_Buffer(LBUF);
    if (buf.buf==NULL) return JBXL_MALLOC_ERROR;
    for (nd=node->next; nd!=NULL; nd=nd->ysis) {
        if (nd->ldat.id==XML_CONTENT_NODE && nd->ldat.key.buf!=NULL) {
            if (cat_s2Buffer((const char*)nd->ldat.key.buf, &buf)<0) {
                free_Buffer(&buf);
                return JBXL_MALLOC_ERROR;
            }
        }
    }
    if (trim) {
        // 前後の空白を除く
        int b = 0, e = buf.vldsz;
        while (b<e && _llsd_xml_is_space(buf.buf[b])) b++;
        while (e>b && _llsd_xml_is_space(buf.buf[e-1])) e--;
        if (b>0) memmove(buf.buf, buf.buf + b, (size_t)(e - b));
        buf.vldsz = e - b;
        buf.buf[buf.vldsz] = '\0';
    }
    *text = buf;
    return JBXL_NORMAL;
}


/// @<key@> の内容（内容ノードの連結．コメントは除く．空白を含めて比べる）が key と一致するか（領域を確保しない）
static int  _llsd_xml_key_equal(tXML* kn, const char* key)
{
    size_t klen = strlen(key), pos = 0;
    tXML* nd;
    for (nd=kn->next; nd!=NULL; nd=nd->ysis) {
        if (nd->ldat.id==XML_COMMENT_NODE) continue;
        if (nd->ldat.id!=XML_CONTENT_NODE) return FALSE;
        if (nd->ldat.key.buf==NULL) continue;
        size_t len = strlen((const char*)nd->ldat.key.buf);
        if (len > klen - pos || memcmp(key + pos, nd->ldat.key.buf, len)) return FALSE;
        pos += len;
    }
    return (pos==klen) ? TRUE : FALSE;
}


/**
int  llsd_xml_leaf_text(tXML* node, Buffer* text)

LLSD XML のスカラー要素（<integer>，@<key@> 等）の内容を得る．子は内容ノードとコメントだけ（または無し）でなければならない．
複数の内容ノード（コメントで分かれている場合等）は連結し，前後の空白（' '，'\\t'，'\\r'，'\\n'）を除く．@n
map のキーの比較（llsd_xml_check() の重複キー，llsd_xml_map_value()）は，この関数と異なり前後の空白を除かない
（llsd_xml_check() の説明を参照）．

@param  node  要素．
@param[out] text  内容．呼出し側で free_Buffer() する．失敗した場合は buf==NULL．NULL の場合は検査だけ行う．
@retval JBXL_NORMAL        成功．
@retval JBXL_ERROR         スカラー要素の形式でない（子に要素等がある，NULL）．
@retval JBXL_MALLOC_ERROR  メモリの確保に失敗した．
*/
int  llsd_xml_leaf_text(tXML* node, Buffer* text)
{
    return _llsd_xml_text(node, text, TRUE);
}


static int  _llsd_str_cmp(const void* a, const void* b)
{
    return strcmp(*(const char* const*)a, *(const char* const*)b);
}


static int  _llsd_xml_check_value(tXML* node, int depth, int flags, int max_depth)
{
    if (node==NULL || node->ldat.id!=XML_NAME_NODE || node->ldat.key.buf==NULL) return JBXL_ERROR;
    if (depth>max_depth) return JBXL_ERROR;
    const char* name = (const char*)node->ldat.key.buf;

    if (!strcmp(name, "map") || !strcmp(name, "array")) {
        int map = !strcmp(name, "map");
        int expect_key = TRUE;
        int nkeys = 0;
        tXML* nd;
        // 要素の間の空白以外の内容，コメント以外のノードは不正．map は key と値の対
        for (nd=node->next; nd!=NULL; nd=nd->ysis) {
            if (nd->ldat.id==XML_COMMENT_NODE) continue;
            if (nd->ldat.id==XML_CONTENT_NODE) {
                if (!_llsd_xml_blank(nd->ldat.key.buf)) return JBXL_ERROR;
                continue;
            }
            if (nd->ldat.id!=XML_NAME_NODE) return JBXL_ERROR;
            if (map && expect_key) {
                if (!_llsd_xml_is_node(nd, "key") || llsd_xml_leaf_text(nd, NULL)!=JBXL_NORMAL) return JBXL_ERROR;
                nkeys++;
                expect_key = FALSE;
            }
            else {
                int ret = _llsd_xml_check_value(nd, depth + 1, flags, max_depth);
                if (ret<0) return ret;
                expect_key = TRUE;
            }
        }
        if (map && !expect_key) return JBXL_ERROR;      // map の最後のキーに値が無い

        // 重複するキー（内容ノードの連結で比べる．前後の空白も区別する．llsd_xml_map_value() と同じ）
        if (map && (flags & LLSD_CHECK_UNIQUE_KEY) && nkeys>1) {
            Buffer* texts = (Buffer*)malloc(sizeof(Buffer)*(size_t)nkeys);
            char**  ptrs  = (char**)malloc(sizeof(char*)*(size_t)nkeys);
            int ret = JBXL_NORMAL;
            int k = 0;
            if (texts==NULL || ptrs==NULL) ret = JBXL_MALLOC_ERROR;
            expect_key = TRUE;
            for (nd=node->next; nd!=NULL && ret==JBXL_NORMAL; nd=nd->ysis) {
                if (nd->ldat.id!=XML_NAME_NODE) continue;
                if (expect_key) {
                    ret = _llsd_xml_text(nd, &texts[k], FALSE);
                    if (ret==JBXL_NORMAL) {
                        ptrs[k] = (char*)texts[k].buf;
                        k++;
                    }
                }
                expect_key = !expect_key;
            }
            if (ret==JBXL_NORMAL) {
                int i;
                qsort(ptrs, (size_t)k, sizeof(char*), _llsd_str_cmp);
                for (i=1; i<k; i++) {
                    if (!strcmp(ptrs[i-1], ptrs[i])) {
                        ret = JBXL_ERROR;
                        break;
                    }
                }
            }
            if (texts!=NULL) {
                int i;
                for (i=0; i<k; i++) free_Buffer(&texts[i]);
                free(texts);
            }
            if (ptrs!=NULL) free(ptrs);
            if (ret<0) return ret;
        }
        return JBXL_NORMAL;
    }

    static const char* scalars[] = { "undef", "boolean", "integer", "real", "uuid", "string", "date", "uri", "binary", NULL };
    int i;
    for (i=0; scalars[i]!=NULL; i++) {
        if (!strcmp(name, scalars[i])) return llsd_xml_leaf_text(node, NULL);
    }
    return JBXL_ERROR;
}


/**
int  llsd_xml_check(tXML* node, int flags, int max_depth)

LLSD XML の値の要素 node（@<map@>，@<array@>，スカラー要素）の形式を検査する．

<ul>
<li>map は @<key@> と値の要素の対の並び．array は値の要素の並び．要素の間には空白とコメントだけを許す．</li>
<li>スカラー要素（undef, boolean, integer, real, uuid, string, date, uri, binary）は子に要素を持たない（内容とコメントだけ）．
  内容の値（数値の書式等）は検査しない．</li>
<li>入れ子の深さは node が 0 で，max_depth まで（上限 LLSD_CHECK_MAX_DEPTH）．</li>
<li>flags に LLSD_CHECK_UNIQUE_KEY を指定した場合，map の重複キーを拒否する．</li>
</ul>

キーの比較（重複キーの検査と llsd_xml_map_value() で同じ）
<ul>
<li>@<key@> の内容ノードを連結した文字列（コメントは除く）を，空白を含めて完全に一致するかで比べる．内容の無い @<key@> は空文字列．</li>
<li>tXML のパーサ（xml_parse()）は内容ノードの前後の空白を除き，空白だけの内容ノードを作らないため，XML のテキストから
  作った tXML では，キーの前後の空白と，コメントの前後の空白は区別されない（"a <!-- c --> b" は "ab"）．
  これは tXML のパーサの仕様であり，XML の文字データの厳密な比較ではない．</li>
<li>実体参照（&amp; 等）と CDATA は展開しない（CDATA を含む @<key@> は不正な形式とする）．</li>
<li>llsd_bin_parse() 等で作った tXML（内容ノードに前後の空白がある場合）では，前後の空白も区別する（バイナリ LLSD の
  llsd_bin_check() の重複キーの検査と同じ）．</li>
</ul>

この関数は構造（要素の並び）の検査であり，LLSD の値の妥当性（数値，UUID，日付，Base64 等の書式）は検査しない．

@param  node       値の要素
@param  flags      検査の条件 (LLSD_CHECK_...)
@param  max_depth  許容する入れ子の深さ
@retval JBXL_NORMAL        正しい．
@retval JBXL_ERROR         不正な形式．
@retval JBXL_MALLOC_ERROR  メモリの確保に失敗した．
*/
int  llsd_xml_check(tXML* node, int flags, int max_depth)
{
    if (max_depth<0) max_depth = 0;
    if (max_depth>LLSD_CHECK_MAX_DEPTH) max_depth = LLSD_CHECK_MAX_DEPTH;
    return _llsd_xml_check_value(node, 0, flags, max_depth);
}


/**
tXML*  llsd_xml_get_root(tXML* xml, const char* name)

LLSD XML（llsd_bin_parse() の結果等）のルートの値の要素（アンカー → @<llsd@> → 最初の要素）を返す．
xml がアンカー，@<llsd@>，またはルートの要素自身の場合に対応する．ルートの要素の名前が name でなければ NULL．

@param  xml   XML．
@param  name  ルートの要素の名前（"map"，"array" 等）．
@return ルートの要素．無い場合は NULL．
*/
tXML*  llsd_xml_get_root(tXML* xml, const char* name)
{
    if (xml==NULL || name==NULL) return NULL;
    tXML* node = xml;
    int i;
    for (i=0; i<3 && node!=NULL; i++) {
        if (node->ldat.id==XML_NAME_NODE && node->ldat.key.buf!=NULL) {
            if (!strcmp((const char*)node->ldat.key.buf, name)) return node;
            if (strcmp((const char*)node->ldat.key.buf, "llsd")) return NULL;
        }
        else if (node->ldat.id!=XML_ANCHOR_NODE) {
            return NULL;
        }
        // アンカーまたは <llsd> の最初の子（ネームノード）
        tXML* child = node->next;
        while (child!=NULL && child->ldat.id!=XML_NAME_NODE) child = child->ysis;
        node = child;
    }
    return NULL;
}


/**
tXML*  llsd_xml_map_value(tXML* map, const char* key)

LLSD XML の map の直下の子だけを調べ，@<key@> の内容が key と完全に一致する最初の要素の次の要素（値）を返す．@n
下の階層の map は検索しない（深い階層の同名のキーを取得しない）．@n
キーの比較は llsd_xml_check() の重複キーの検査と同じ（内容ノードの連結．コメントは除く．空白を含めて比較する．
内容の無い @<key@> は空文字列）．子に要素や CDATA を持つ @<key@> は一致しない．

@param  map  LLSD の map のノード．
@param  key  キー．
@return 値の要素のノード．無い場合は NULL．
*/
tXML*  llsd_xml_map_value(tXML* map, const char* key)
{
    if (map==NULL || key==NULL || map->ldat.id!=XML_NAME_NODE || map->ldat.key.buf==NULL || strcmp((const char*)map->ldat.key.buf, "map")) return NULL;

    tXML* kn = map->next;
    while (kn!=NULL) {
        if (kn->ldat.id!=XML_NAME_NODE) { kn = kn->ysis; continue;}
        // 値（次のネームノード）
        tXML* vn = kn->ysis;
        while (vn!=NULL && vn->ldat.id!=XML_NAME_NODE) vn = vn->ysis;
        if (vn==NULL) break;
        if (kn->ldat.key.buf!=NULL && !strcmp((const char*)kn->ldat.key.buf, "key")) {
            // <key> の内容（内容ノードの連結．重複キーの検査と同じ比較）
            if (_llsd_xml_key_equal(kn, key)) return vn;
        }
        kn = vn->ysis;
    }
    return NULL;
}

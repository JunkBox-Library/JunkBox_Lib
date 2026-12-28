/**
@brief   LLSD用ライブラリヘッダ（サブセット版）
@file    llsd_tool.c
@author  Fumi.Iseki (C)
@sa https://wiki.secondlife.com/wiki/LLSD
@sa https://polaris.star-dust.jp/pukiwiki/?LLSD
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
tXML*  llsd_bin_get_block_data(uByte* buf, int sz, const char* key)

llmeshファイルのヘッダ部分の keyを参照し，圧縮されたボディデータから該当ブロックデータを取り出してXML形式に変換する．

@param buf  llmeshファイルのヘッダ部分のバイナリデータ
@param sz   buf のサイズ
@param key  取り出すブロックデータのキー．Ex.) "hight_lod", "medium_lod", "low_lod", "lowest_lod", "physics_convex", "skin", etc...
@sa https://wiki.secondlife.com/wiki/LLSD

@return  指定された keyのデータの XML形式．
*/
tXML*  llsd_bin_get_block_data(uByte* buf, int sz, const char* key)
{
    int hdsz  = llsd_bin_get_length(buf, sz);
    tXML* xml = llsd_bin_parse(buf, hdsz);

    int ofst = -1, size = -1;
    if (llsd_xml_contain_key(xml, key)){
        ofst = llsd_xml_get_content_int(xml, key, "offset");
        size = llsd_xml_get_content_int(xml, key, "size");
    }
    del_all_xml(&xml);
    if (hdsz<=0 || ofst<0 || size<=0 || ofst>sz-hdsz || size>sz-hdsz-ofst) return NULL;

    //
    Buffer enc = set_Buffer(buf+ofst+hdsz, size);
    Buffer dec = gz_decode_data(enc);
    free_Buffer(&enc);

    hdsz = dec.state>=0 ? llsd_bin_get_length(dec.buf, dec.vldsz) : 0;
    if (dec.vldsz!=hdsz) PRINT_MESG("Warning: llsd_bin_get_block_data:i mismarch of data size (%d != %d)\n", hdsz, dec.vldsz);
    xml = hdsz>0 ? llsd_bin_parse(dec.buf, hdsz) : NULL;
    free_Buffer(&dec);

    return xml;
}


/**
uWord*  llsd_bin_get_skin_weight(uByte* buf, int sz, int vertex_num, int* joints_num)

llmesh の LODデータから weight データを抜き出して，uWord の 2次元配列に格納する．

@param  buf : weightデータが格納されたバイナリデータ．
@param  sz  : buf のサイズ．
@param  vertex_num : 対応する頂点の数．

@retval *joints_num : joint の総数．
@retval 2Byte の Weightデータ．weight[頂点番号*(*joints_num) + joint番号]．要 free()
@retval NULL : 引数が不正（buf==NULL, sz<=0, vertex_num<=0），データの長さと頂点の数が合わない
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


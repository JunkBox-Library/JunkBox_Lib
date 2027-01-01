/**
@brief   JSON の文字列・ファイルを解析して tJson のツリーに変換し，検索，編集，文字列への逆変換を行う簡易ライブラリ
@file
@version 1.3.0
@author  Fumi.Iseki (C)
@date    2027/01/01

分割して届くデータを順に解析することもできる．配列の中をどの深さまで解析するかは引数で指定する．
ツリーは使用後に del_json() で解放する．

@par タイトル
サブセット版 JSON 簡易 Parser

@attention
全てのパターンのパース可能性は保障しない．@n

@see     tJson
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include "tjson.h"
#include "jbxl_state.h"


//////////////////////////////////////////////////////////////////////////////////////////////////////
// Parser
//

/**
tJson*  json_parse(const char* str, int num)

文字列のJSONデータを解釈して，tJsonのツリーを生成する．
ツリーのトップは JSON_ANCHOR_NODE となる．
シーケンス処理で書いたので，だらだら．
あまり複雑なものはパースできない．たぶん．

@param  str  文字列の JSONデータへのポインタ．
@param  num  0 配列を処理しない．高速．@n
             1 配列を処するが，配列の中の JSONデータは処理しない．@n
             2 配列の中の { } を処理する．@n
             N 配列処理 + 再帰処理 の段数．
@return JSONデータを格納した tJsonのアンカーへのポインタ．
@return エラーの場合，next以下のノードにはエラーを起こす直前までの内容が保存される
@retval state: エラーを起こした場合 stateに JBXL_JSON_PARSED 以外の値（負数）が入る．
@attention 入れ子の深さが JBXL_JSON_MAX_DEPTH（既定 1000．最上位のオブジェクトが深さ 0 なので 1001段まで）を超える入力は拒否し，state に JBXL_JSON_PARSE_ERROR が入る．

@code
    tJson* json = json_parse("{\"A\": \"XYZ\"}");
@endcode
*/
tJson*  json_parse(const char* str, int num)
{
    if (str==NULL) return NULL;

    int state = JBXL_JSON_DEFAULT_STATE;
    char* pp = (char*)str;

    while(*pp!='{' && *pp!='[' && *pp!='\0') pp++;
    if (*pp=='\0') return NULL;
    if (*pp=='[') state = JBXL_JSON_ARRAY;

    tJson* json = new_json_anchor_node();                    // アンカー
    if (json==NULL) return NULL;

    // パース
    tJson* node = json_parse_prop(json, pp, num);
    if (node==NULL || node->state<0) return node;
    if (node->state==JBXL_JSON_PARSE_TERM) return node;     // 中途半端な入力

    // 元に戻ったか？
    if (json==node) {
        json->state = JBXL_JSON_PARSED;
    }
    else {
        json->state = JBXL_JSON_NOT_CLOSED;
    }

    // JSON rootの数
    if (json->next!=NULL && state!=JBXL_JSON_ARRAY) {
        int n = 0;
        node = json->next;
        while(node!=NULL) {
            if (node->ldat.id==JSON_BRACKET_NODE) n++;
            node = node->ysis;
        }
        if (n!=1) json->state = JBXL_JSON_MULTI_ROOT;
    }
    else json->state = state;

    return json;
}


static Buffer  json_pack_value(const char* text, int length)
{
    Buffer temp = set_Buffer((void*)text, length);
    Buffer value = pack_Buffer(temp, '\0');
    free_Buffer(&temp);
    return value;
}


/**
tJson*  json_parse_prop(tJson* json, const char* str, int num)

JSON Main パーサ．@n
先頭に姉妹ノードがない場合は json にNULLを指定しても可．@n
処理に json->ctrl を使用（分割シーケンス処理用．プログラム中で書き換えられる）．@n

@param  json JSONデータへのポインタ．@n
             NULLでない場合は，このデータの後に結果が付加される．NULLの場合はアンカー付き．@n
@param  str  パースする文字列．
@param  num  0 配列を処理しない．高速．@n
             1 配列を処するが，配列の中の JSONデータは処理しない．@n
             2 配列の中の { } を処理する．@n
             N 配列処理 + 再帰処理 の段数．
@return JSONデータを格納したポインタ．完全にパースできれば，トップを指している筈．
@attention 入れ子の深さが JBXL_JSON_MAX_DEPTH（既定 1000）を超えると，state に JBXL_JSON_PARSE_ERROR を入れて処理を止める．
*/
tJson*  json_parse_prop(tJson* json, const char* str, int num)
{
    char*  pp   = (char*)str;
    char*  pt   = NULL;
    tJson* node = NULL;
    tJson* trgt = NULL;
    int  valflg = OFF;

    if (str==NULL) {
        if (json!=NULL) json->state = JBXL_ARGS_ERROR;
        return json;
    }
    if (json==NULL) {
        json = new_json_anchor_node();
        if (json==NULL) return NULL;
    }

    while (*pp!='\0') {
        // 
        if (*pp=='{') {
            //PRINT_MESG("open  { \n");
            pp++;
            //
            if (json->ctrl!=JBXL_JSON_NODE_OPENED) {
                if (valflg==OFF || json->depth<0) {
                    node = new_json_node();
                    if (node==NULL) {
                        json->state = JBXL_MALLOC_ERROR;
                        return json;
                    }
                    node->ldat.id = JSON_BRACKET_NODE;
                    node->ldat.lv = JSON_VALUE_OBJ;
                    json = add_tTree_node(json, node);
                }
                else {
                    if (json->yngr==NULL) {
                        json->state = JBXL_JSON_PARSE_ERROR;
                        return json;
                    }
                    json = json->yngr;
                    json->ldat.lv = JSON_VALUE_OBJ;
                }
                if (json->depth>JBXL_JSON_MAX_DEPTH) {      // 入れ子が深すぎる
                    json->state = JBXL_JSON_PARSE_ERROR;
                    return json;
                }
                valflg = OFF;
            }
            json->ctrl = JBXL_NONE;

            // 次の \", \', {, } を見つける
            pt = pp;
            //while (*pt!='\0' && *pt!='\'' && *pt!='\"' && *pt!='{' && *pt!='}') pt++;
            while(*pt!='\0') {
                while(*pt=='\\') pt += pt[1]=='\0' ? 1 : 2;
                if (*pt!='\0') {
                    if (*pt=='\'' || *pt=='\"' || *pt=='{' || *pt=='}') break;
                    pt++;
                }
            }
            if (*pt=='\0') {
                json->ctrl = JBXL_JSON_NODE_OPENED;
                return _json_parse_term(json, NULL, NULL, "{");
            }

            pp = pt;
            if (*pp=='\"' || *pp=='\'') {
                pt = skip_string_end(pp);
                if (*pt=='\0') {
                    json->ctrl = JBXL_JSON_NODE_OPENED;
                    return _json_parse_term(json, pp, pt, "{");
                }

                int len = (int)(pt - pp) - 1 ;
                node = new_json_node();
                if (node==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                node->ldat.key = set_Buffer(pp + 1, len);
                if (node->ldat.key.buf==NULL) {
                    del_json(&node);
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                node->ldat.id  = JSON_DATA_NODE;
                node->ldat.lv  = JSON_VALUE_NULL;
                trgt = add_tTree_node(json, node);

                pt = pt + 1; 
                while(*pt!=',' && *pt!=':' && *pt!='}' && *pt!='\0') pt++; 
                if (*pt=='\0') {
                    json->state = JBXL_JSON_PARSE_TERM;
                    return json; 
                }
                pp = pt;
            }
        }

        //
        else if (*pp=='[') {
            //PRINT_MESG("open  [ \n");
            pt = skip_char_pair(pp, '[', ']');
            if (*pt=='\0') {
                json = _json_parse_term(json, pp, pt, "[");
                return json;
            }
            if (valflg==OFF || json->depth<0) { // アンカーのみ
                node = new_json_node();
                if (node==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                node->ldat.id = JSON_ARRAY_NODE;
                node->ldat.lv = JSON_VALUE_ARRAY;
                add_tTree_node(json, node);
            }
            if (json->yngr!=NULL) {
                int len = (int)(pt - pp) + 1;
                Buffer value = json_pack_value(pp, len);
                if (value.buf==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                free_Buffer(&json->yngr->ldat.val);
                json->yngr->ldat.val = value;
                json->yngr->ldat.lv  = JSON_VALUE_ARRAY;
            }
            valflg = OFF;

            if (num>0 && json->yngr!=NULL) {
                tJson* array = _json_array_parse(json->yngr, num-1);
                if (array->state<0) {
                    json->state = array->state;
                    return json;
                }
            }

            pt++; 
            while(*pt!=',' && *pt!='}' && *pt!='{' && *pt!='[' && *pt!='\0') pt++;
            if (*pt=='\0') {
                if (json->depth>0) json->state = JBXL_JSON_PARSE_TERM;
                return json;    
            }
            //
            pp = pt;
        }

        //
        else if (*pp==',') {
            //PRINT_MESG("next  , \n");
            pt = pp + 1;
            // 次の \", \', {, } を見つける
            //while (*pt!='\0' && *pt!='\'' && *pt!='\"' && *pt!='{' && *pt!='}' && *pt!='[') pt++;
            while(*pt!='\0') {
                while(*pt=='\\') pt += pt[1]=='\0' ? 1 : 2;
                if (*pt!='\0') {
                    if (*pt=='\'' || *pt=='\"' || *pt=='{' || *pt=='}' || *pt=='[') break;
                    pt++;
                }
            }
            if (*pt=='\0') {
                json = _json_parse_term(json, NULL, NULL, ",");
                return json;
            }

            pp = pt;
            if (*pp=='\"' || *pp=='\'') {
                pt = skip_string_end(pp);
                if (*pt=='\0') {
                    json = _json_parse_term(json, pp, pt, ",");
                    return json;    
                }

                int len = (int)(pt - pp) - 1 ;
                node = new_json_node();
                if (node==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                node->ldat.key = set_Buffer(pp + 1, len);
                if (node->ldat.key.buf==NULL) {
                    del_json(&node);
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                node->ldat.id  = JSON_DATA_NODE;
                node->ldat.lv  = JSON_VALUE_NULL;
                trgt = add_tTree_node(json, node);

                pt = pt + 1; 
                while(*pt!=',' && *pt!=':' && *pt!='}' && *pt!='\0') pt++; 
                if (*pt=='\0') {
                    json->state = JBXL_JSON_PARSE_TERM;
                    return json;    
                }
                pp = pt;
            }
        }

        //
        else if (*pp==':') {
            //PRINT_MESG("next  : \n");
            pt = pp + 1;
            while (*pt==' ') pt++;
            if (*pt=='\0') {
                json = _json_parse_term(json, NULL, NULL, ":");
                return json;
            }
            pp = pt;

            if (*pp!='{' && *pp!='[') {
                while(*pt==' ') pt++;
                if (*pt!='\0') while (*pt=='\\') pt += pt[1]=='\0' ? 1 : 2;
                //
                if (*pp=='\'' || *pp=='\"') {
                    pt = skip_string_end(pt);
                    if (*pt!='\0') pt++;
                }
                while (*pt!=',' && *pt!='{' && *pt!='}' && *pt!='\0') pt++;

                if (*pt=='\0') {
                    json = _json_parse_term(json, pp, pt, ":");
                    return json;    
                }
                char* end = pt;
                while (end>pp && (end[-1]==' ' || end[-1]==0x0a || end[-1]==0x0d)) end--;

                if (trgt==NULL) trgt = json->yngr;
                if (trgt==NULL || end==pp) {
                    json->state = JBXL_JSON_PARSE_ERROR;
                    return json;
                }
                int len = (int)(end - pp);
                Buffer value = json_pack_value(pp, len);
                if (value.buf==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                free_Buffer(&trgt->ldat.val);
                trgt->ldat.val = value;
                //
                if (*pp=='\"' || *pp=='\'') trgt->ldat.lv = JSON_VALUE_STR;
                else {
                    char* val = (char*)trgt->ldat.val.buf;
                    if (!strcasecmp("true", val) || !strcasecmp("false", val)) trgt->ldat.lv = JSON_VALUE_BOOL;
                    else {
                        int num = is_number((unsigned char*)val);
                        if      (num==1) trgt->ldat.lv = JSON_VALUE_INT;
                        else if (num==2) trgt->ldat.lv = JSON_VALUE_REAL;
                        else  trgt->ldat.lv = JSON_VALUE_UNRESOLV;
                    }
                }

                pp = pt;
            }
            else {
                valflg = ON; // ':{' or ':['
            }
        }

        //
        else if (*pp=='}') {
            //PRINT_MESG("close } \n");
            if (json->prev!=NULL) json = json->prev;
            //
            pt = pp = pp + 1;
            while (*pt!=',' && *pt!='}' && *pt!='{' && *pt!='\0') pt++;
            if (*pt=='\0' && json->depth>0) {
                json->state = JBXL_JSON_PARSE_TERM;
                return json;    
            }
            pp = pt;
        }

        //
        else {
            pp++;
        }
    }

    if (json->ldat.id==JSON_TEMP_NODE) {
        tJson* temp = json->next;
        del_json_node(&json);
        json = temp;
    }

    if (json!=NULL) json->state = JBXL_JSON_PARSED;
    return json;
}


/**
tJson*  _json_array_parse(tJson* json, int num)

JSONデータの 配列ノードの値（配列データ）を処理する．

@param   json  配列処理を行う JSON ノードデータ．
@param   num   配列処理の残り段数．
@return  処理された JSON ノードデータ．
*/
tJson*  _json_array_parse(tJson* json, int num)
{
    char* pp = (char*)(json->ldat.val.buf);
    //
    json = json_array_parse(json, pp, num);
    free_Buffer(&(json->ldat.val));

    return json;
}


/**
tJson*  json_array_parse(tJson* json, const char* str, int num)

JSONデータの 配列ノードの値（配列データ）を処理する．@n
先頭に姉妹ノードがない場合は json にNULLを指定しても可．@n

ただし配列なので，先頭は姉妹ノードだらけ．アンカーノードが必要．@n
その状態で それでもNULLを指定した場合は，この関数外で TOPの JSON_TEMP_NODE を上手く処理すること．

@param   json  JSON ノードデータ．NULLでない場合は，このデータの後に結果が付加される．@n
               NULLでも可．
@param   str   配列処理を行うデータ．
@param   num   配列処理の残り段数．
@return  処理された JSON ノードデータ．
*/
tJson*  json_array_parse(tJson* json, const char* str, int num)
{
    char* pp = (char*)str;
    char* pt;
    if (pp==NULL || *pp!='[') return json;

    if (json==NULL) {
        json = new_json_node();
        if (json==NULL) return NULL;
        json->ldat.id = JSON_TEMP_NODE;
        json->ldat.lv = JSON_VALUE_NULL;
    }
    else {
        json->ldat.id = JSON_ARRAY_NODE;
        json->ldat.lv = JSON_VALUE_ARRAY;
    }

    //
    pp++;
    while (*pp!='\0') {
        while (*pp==' ') pp++;
        while (*pp=='\\') pp += pp[1]=='\0' ? 1 : 2;
        if (*pp=='\0') break;

        //
        if (*pp=='[') {
            pt = skip_char_pair(pp, '[', ']');
            if (*pt=='\0') break;

            tJson* node = new_json_node();
            if (node==NULL) {
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.id = JSON_ARRAY_NODE;
            node->ldat.lv = JSON_VALUE_ARRAY;
            add_tTree_node(json, node);
            //
            if (json->yngr!=NULL) {
                int len = (int)(pt - pp) + 1;
                Buffer value = json_pack_value(pp, len);
                if (value.buf==NULL) {
                    json->state = JBXL_MALLOC_ERROR;
                    return json;
                }
                free_Buffer(&json->yngr->ldat.val);
                json->yngr->ldat.val = value;
                json->yngr->ldat.lv  = JSON_VALUE_ARRAY;
            }
            if (num>0 && json->yngr!=NULL) {
                tJson* array = _json_array_parse(json->yngr, num-1);
                if (array->state<0) {
                    json->state = array->state;
                    return json;
                }
            }

            pp = pt + 1;
        }

        //
        else if (*pp==']') {
            return json;
        }

        //
        else if (*pp=='\'' || *pp=='\"') {
            char ch = *pp;
            pt = pp + 1;
            while (*pt!='\0') {
                while (*pt=='\\') pt += pt[1]=='\0' ? 1 : 2;
                if (*pt!='\0') {
                    if (*pt==ch) break;
                    pt++;
                }
            }

            if (*pt=='\0') break;
            int len = (int)(pt - pp) + 1 ;
            tJson* node = new_json_node();
            if (node==NULL) {
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.key = make_Buffer_bystr("ARRAY_VALUE");
            node->ldat.val = json_pack_value(pp, len);
            if (node->ldat.key.buf==NULL || node->ldat.val.buf==NULL) {
                del_json(&node);
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.id  = JSON_ARRAY_VALUE_NODE;
            node->ldat.lv  = JSON_VALUE_STR;
            add_tTree_node(json, node);

            pp = pt + 1;
        }

        //
        else if (*pp=='{') {
            pt = skip_char_pair(pp, '{', '}');
            if (*pt=='\0') break;

            int len = (int)(pt - pp) + 1 ;
            tJson* node = new_json_node();
            if (node==NULL) {
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.key = make_Buffer_bystr("ARRAY_VALUE");
            node->ldat.val = json_pack_value(pp, len);
            if (node->ldat.key.buf==NULL || node->ldat.val.buf==NULL) {
                del_json(&node);
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.id  = JSON_ARRAY_VALUE_NODE;
            node->ldat.lv  = JSON_VALUE_OBJ;
            
            if (num>0) {
                Buffer source = node->ldat.val;
                node->ldat.val = init_Buffer();
                tJson* parsed = json_parse_prop(node, (char*)source.buf, num-1);
                free_Buffer(&source);
                if (parsed==NULL || parsed->state<0) {
                    json->state = parsed==NULL ? JBXL_JSON_PARSE_ERROR : parsed->state;
                    del_json(&node);
                    return json;
                }
                node = parsed;
                add_tTree_node(json, node);
                del_json_node(&node);           // ノードを詰める
            }
            else {
                add_tTree_node(json, node);
            }

            pp = pt + 1;
        }

        //
        else if (*pp==',') {
            pp++;
        }

        //
        else {
            pt = skip_chars(pp, ",}]");
            if (pt==NULL) break;

            int len = (int)(pt - pp);
            tJson* node = new_json_node();
            if (node==NULL) {
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.key = make_Buffer_bystr("ARRAY_VALUE");
            node->ldat.val = json_pack_value(pp, len);
            if (node->ldat.key.buf==NULL || node->ldat.val.buf==NULL) {
                del_json(&node);
                json->state = JBXL_MALLOC_ERROR;
                return json;
            }
            node->ldat.id  = JSON_ARRAY_VALUE_NODE;

            if (*pp=='\"' || *pp=='\'') node->ldat.lv = JSON_VALUE_STR;
            else {
                const char* val = (const char*)node->ldat.val.buf;
                if (!strcasecmp("true", val) || !strcasecmp("false", val)) node->ldat.lv = JSON_VALUE_BOOL;
                else {
                    int num = is_number((unsigned char*)val);
                    if      (num==1) node->ldat.lv = JSON_VALUE_INT;
                    else if (num==2) node->ldat.lv = JSON_VALUE_REAL;
                    else  node->ldat.lv = JSON_VALUE_UNRESOLV;
                }
            }

            add_tTree_node(json, node);
            pp = pt;
            if (*pp=='}') break;
        }
    }

    json->state = JBXL_JSON_PARSE_TERM;
    return json;
}


/**
tJson*  _json_parse_term(tJson* json, const char* st, const char* ed, const char* com)

入力データが途中で終了した場合の処理
*/
tJson*  _json_parse_term(tJson* json, const char* st, const char* ed, const char* com)
{
    if (json==NULL) return NULL;

    json->state = JBXL_JSON_PARSE_TERM;
    if (com!=NULL) {
        free_Buffer(&json->ldat.val);
        json->ldat.val = set_Buffer((void*)com, -1);
        if (json->ldat.val.buf==NULL) {
            json->state = JBXL_MALLOC_ERROR;
            return json;
        }
        if (st!=NULL && ed!=NULL) {
            int len = (int)(ed - st) + 1;
            if (json->ldat.val.buf==NULL || cat_b2Buffer((char*)st, &(json->ldat.val), len)<0) {
                json->state = JBXL_MALLOC_ERROR;
            }
            else json->ldat.val.vldsz = (int)strlen((char*)json->ldat.val.buf);
        }
    }    
    return json;
}


/**
tJson*  json_parse_seq(tJson* json, const char* str, int num)

断片化した JSONデータを読み込んで処理する．@n
処理途中の戻り値は色々な場所を指すが，最期までパースできれば，戻り値はトップに戻る．

@code
    tJson* json;
    json = json_parse_seq(NULL, pp1, 99);
    json = json_parse_seq(next, pp2, 99);
    json = json_parse_seq(next, pp3, 99);
@endcode

@param  json  前回の戻り値．最初に呼び出す時は NULL
@param  str   JSON の文字列の断片．NULL の場合は何もしないで json を返す
@param  num   パースする回数（json_parse_prop() の num と同じ）
@return パースの途中の位置を指すノード．次の呼び出しの json に渡す
*/
tJson*  json_parse_seq(tJson* json, const char* str, int num)
{
    if (str==NULL) return json;
    if (json==NULL) {
        json = json_parse_prop(NULL, str, num);
        return json;
    }

    Buffer buf = dup_Buffer(json->ldat.val);
    free_Buffer(&(json->ldat.val));
    if (cat_s2Buffer((char*)str, &buf)<0 || buf.buf==NULL) {
        free_Buffer(&buf);
        json->state = JBXL_MALLOC_ERROR;
        return json;
    }

    json->state = JBXL_JSON_DEFAULT_STATE;
    json = json_parse_prop(json, (char*)buf.buf, num);
    free_Buffer(&buf);

    return json;
}



//////////////////////////////////////////////////////////////////////////////////////////////////////
// 逆 Parser
//

/// 逆パース用のバッファ追加関数 (txml.c の _xml_cat_s2Buffer() と同じ)．追加に失敗した場合は buf->state に負数を設定する．
/// buf->state が負数の場合は何もしない．str (src) が NULL の場合は何も追加しない (エラーではない．従来の出力と同じ)．
static void  _json_cat_s2Buffer(const void* str, Buffer* buf)
{
    if (buf==NULL || buf->state<0 || str==NULL) return;
    int ret = cat_b2Buffer((void*)str, buf, -1);
    if (ret<0) buf->state = ret;
}


static void  _json_cat_Buffer(Buffer* src, Buffer* buf)
{
    if (buf==NULL || buf->state<0 || src==NULL || src->buf==NULL) return;
    int ret = cat_Buffer(src, buf);
    if (ret<0) buf->state = ret;
}


// 逆パースのバッファの初期の大きさ．ノード数 * LSDATA (int の溢れを避けて 64MiB で打ち切る．足りない分は連結で伸ばす)
#define  JBXL_JSON_INVERSE_INIT_MAX  (64*1024*1024)
static int  _json_inverse_init_size(int cnt)
{
    if (cnt<=0) return LSDATA;
    if (cnt>JBXL_JSON_INVERSE_INIT_MAX/LSDATA) return JBXL_JSON_INVERSE_INIT_MAX;
    return cnt*LSDATA;
}


/**
Buffer  json_inverse_parse(tJson* pp, int mode)

ppに格納された tJsonデータを mode に従って，元の書式に戻して Bufferに格納する．json_parse() の逆．@n

@param  pp     tJsonデータが格納されたツリーへのポインタ
@param  mode   @b JSON_ONELINE_FORMAT 改行なしの一行にする．
@n             @b JSON_CRLF_FORMAT    ノードの終わりを CR(0x0d), LF(0x0a)で改行する．
@n             @b JSON_INDENT_FORMAT  先頭にインデント("    ")をつけ，ノードごとに改行 CR LF (0x0d,0x0a)する．
@return 変換したJSONデータを格納した Buffer変数．
@return バッファの確保，又は連結に失敗した場合は空の Buffer（buf.buf==NULL）．不完全な JSON は返さない
        （以前は連結の失敗を調べずに，値の欠けた JSON を返していた）．
*/
Buffer  json_inverse_parse(tJson* pp, int mode)
{
    int cnt;
    Buffer buf;

    buf = init_Buffer();
    if (pp==NULL) return buf;
    if (pp->ldat.id==JSON_ANCHOR_NODE) pp = pp->next;
    if (pp==NULL) return buf;

    cnt = count_tTree(pp);
    buf = make_Buffer(_json_inverse_init_size(cnt));
    if (buf.buf==NULL) return init_Buffer();

    if (pp->ctrl!=TREE_NOSIS_NODE) while (pp->esis!=NULL) pp = pp->esis;

    if (mode==JSON_CRLF_FORMAT) {
        _json_to_Buffer(pp, &buf, CRLF, "");
    }
    else if (mode==JSON_INDENT_FORMAT) {
        _json_to_Buffer(pp, &buf, CRLF, "    ");
    }
    else {
        _json_to_Buffer(pp, &buf, "", "");
    }
    if (buf.state<0) {                  // 出力中にバッファへの追加に失敗した．不完全な出力は返さない
        free_Buffer(&buf);
        return init_Buffer();
    }

    return buf;
}


/**
Buffer  json_inverse_parse_opt(tJson* pp, const char* crlf, const char* space)

ppに格納された tJsonデータを指定にしたっがて元の書式に戻して Bufferに格納する．

@param  pp      tJsonデータが格納されたツリーへのポインタ
@param  crlf    json へ戻す時の改行コード
@param  space   インデントを付ける場合の空白やTAB
@return 変換したJSONデータを格納した Buffer変数．失敗した場合は json_inverse_parse() と同じく空の Buffer．
*/
Buffer  json_inverse_parse_opt(tJson* pp, const char* crlf, const char* space)
{
    int cnt;
    Buffer buf;

    buf = init_Buffer();
    if (pp==NULL) return buf;
    if (pp->ldat.id==JSON_ANCHOR_NODE) pp = pp->next;
    if (pp==NULL) return buf;

    cnt = count_tTree(pp);
    buf = make_Buffer(_json_inverse_init_size(cnt));
    if (buf.buf==NULL) return init_Buffer();

    if (pp->ctrl!=TREE_NOSIS_NODE) while (pp->esis!=NULL) pp = pp->esis;
    _json_to_Buffer(pp, &buf, crlf, space);
    if (buf.state<0) {                  // 出力中にバッファへの追加に失敗した．不完全な出力は返さない
        free_Buffer(&buf);
        return init_Buffer();
    }

    return buf;
}


/**
void  _json_to_Buffer(tJson* pp, Buffer* buf, const char* crlf, const char* space)

json_inverse_parse()用の補助関数．
ppに格納された JSONデータを元の書式に戻して Bufferに格納する．

@param  pp     JSONデータが格納されたツリーへのポインタ
@param  buf    変換したJSONデータを格納する Buffer変数．データ格納領域は予め確保しておく.
               バッファへの追加に失敗した場合は buf->state に負数を設定し，以降は追加しない（buf の内容は不完全）．
               buf->state が負数の場合は何もしない．NULL のキーや値は従来どおり何も追加しない（エラーではない）．
@param  crlf   JSONへ戻す時の改行コード（NULL は ""）
@param  space  インデントを付ける場合の空白やTAB（NULL は ""）
*/
void  _json_to_Buffer(tJson* pp, Buffer* buf, const char* crlf, const char* space)
{
    if (pp==NULL) return;
    if (buf==NULL || buf->buf==NULL || buf->state<0) return;
    if (crlf==NULL)  crlf  = "";
    if (space==NULL) space = "";
    //
    if (pp->ldat.id==JSON_ANCHOR_NODE) pp = pp->next;

    if (pp!=NULL) {
        if (pp->ctrl!=TREE_NOSIS_NODE) while(pp->esis!=NULL) pp = pp->esis; // 長女から逆パースを開始．
        do {
            int i;
            if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
            //
            if (pp->ldat.id==JSON_BRACKET_NODE) {
                //PRINT_MESG("JSON_BRACKET_NODE\n");
                _json_cat_s2Buffer("{", buf);
                if (pp->next!=NULL) {
                    if (crlf[0]!='\0') _json_cat_s2Buffer(crlf, buf);
                    _json_to_Buffer(pp->next, buf, crlf, space);
                    if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                }
                //if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                _json_cat_s2Buffer("}", buf);
            }
            //
            else if (pp->ldat.id==JSON_DATA_NODE) {
                //PRINT_MESG("JSON_DATA_NODE\n");
                _json_cat_s2Buffer("\"", buf);
                _json_cat_s2Buffer(pp->ldat.key.buf, buf);
                _json_cat_s2Buffer("\"", buf);
                //
                if (pp->ldat.lv==JSON_VALUE_OBJ) {
                    if (space[0]!='\0') _json_cat_s2Buffer(": {", buf);
                    else                _json_cat_s2Buffer(":{",  buf);
                    if (pp->next!=NULL) {
                        if (crlf[0]!='\0') _json_cat_s2Buffer(crlf, buf);
                        _json_to_Buffer(pp->next, buf, crlf, space);
                        if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                    }
                    //if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                    _json_cat_s2Buffer("}", buf);
                }
                else {
                    if (pp->ldat.lv==JSON_VALUE_NULL) {
                        if (space[0]!='\0') _json_cat_s2Buffer(": null", buf);
                        else                _json_cat_s2Buffer(":null",  buf);
                    }
                    else  {
                        if (space[0]!='\0') _json_cat_s2Buffer(": ", buf);
                        else                _json_cat_s2Buffer(":",  buf);
                        _json_cat_s2Buffer(pp->ldat.val.buf, buf);
                    }
                }
            }
            //
            // array
            else if (pp->ldat.id==JSON_ARRAY_NODE) {
                //PRINT_MESG("JSON_ARRAY_NODE\n");
                if (pp->ldat.key.buf!=NULL) {
                    _json_cat_s2Buffer("\"", buf);
                    _json_cat_s2Buffer(pp->ldat.key.buf, buf);
                    if (space[0]!='\0') _json_cat_s2Buffer("\": ", buf);
                    else                _json_cat_s2Buffer("\":",  buf);
                }
                if (pp->ldat.val.buf!=NULL) {
                    _json_cat_s2Buffer(pp->ldat.val.buf, buf);
                }
                else {
                    _json_cat_s2Buffer("[", buf);
                    if (pp->next!=NULL) {
                        if (crlf[0]!='\0') _json_cat_s2Buffer(crlf, buf);
                        _json_to_Buffer(pp->next, buf, crlf, space);
                        if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                    }
                    //if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                    _json_cat_s2Buffer("]", buf);
                }
            }

            else if (pp->ldat.id==JSON_ARRAY_VALUE_NODE) {
                //PRINT_MESG("JSON_ARRAY_VALUE_NODE\n");
                if (pp->ldat.lv==JSON_VALUE_OBJ) {
                    if (pp->ldat.val.buf==NULL) {
                        _json_cat_s2Buffer("{", buf);
                        if (pp->next!=NULL) {
                            if (crlf[0]!='\0') _json_cat_s2Buffer(crlf, buf);
                            _json_to_Buffer(pp->next, buf, crlf, space);
                            if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                        }
                        //if (space[0]!='\0') for(i=0; i<pp->depth; i++) _json_cat_s2Buffer(space, buf);
                        _json_cat_s2Buffer("}", buf);
                    }
                    else {
                        _json_cat_Buffer(&pp->ldat.val, buf);
                    }
                }
                else {
                    if (pp->ldat.lv==JSON_VALUE_NULL) {
                        _json_cat_s2Buffer("null", buf);
                    }
                    else  {
                        _json_cat_s2Buffer(pp->ldat.val.buf, buf);
                    }
                }
            }

            if (pp->ctrl!=TREE_NOSIS_NODE && pp->ysis!=NULL && 
                pp->prev!=NULL && pp->prev->ldat.id!=JSON_ANCHOR_NODE) _json_cat_s2Buffer(",", buf);
            if (crlf[0]!='\0') _json_cat_s2Buffer(crlf, buf);

            if (pp->ctrl!=TREE_NOSIS_NODE) pp = pp->ysis;
            else                           pp = NULL;
        } while(pp!=NULL);
    }

    return;
}


/**
void  print_json(FILE* fp, tJson* json, int mode)

tJsonデータを modeに従って，fp に出力する.

@param  fp     出力先のファイルポインタ
@param  json   tJsonデータが格納されたツリーへのポインタ
@param  mode   @b JSON_ONELINE_FORMAT 改行なしの一行にする．
@n             @b JSON_CRLF_FORMAT    ノードの終わりを CR LF(0x0d, 0x0a) で改行する．
@n             @b JSON_INDENT_FORMAT  先頭にインデント(TAB 0x09)をつけ，ノードごとに改行 CR LF (0x0d, 0x0a)する．
*/
void  print_json(FILE* fp, tJson* json, int mode)
{
    Buffer buf = json_inverse_parse(json, mode);
    if (buf.buf!=NULL) {
        fprintf(fp, "%s", buf.buf);
        free_Buffer(&buf);
    }

    return;
}


/**
void  print_json_opt(FILE* fp, tJson* json, const char* crlf, const char* space)

tJsonデータを fp に出力する.

@param  fp      出力先のファイルポインタ
@param  json    tJsonデータが格納されたツリーへのポインタ
@param  crlf    json へ戻す時の改行コード
@param  space   インデントを付ける場合の空白やTAB
*/
void  print_json_opt(FILE* fp, tJson* json, const char* crlf, const char* space)
{
    Buffer buf = json_inverse_parse_opt(json, crlf, space);
    if (buf.buf!=NULL) {
        fprintf(fp, "%s", buf.buf);
        free_Buffer(&buf);
    }

    return;
}



/////////////////////////////////////////////////////////////////////////////////////////////
// Tools

/**
tJson*  json_parse_file(const char* fn, int num)

ファイルから読み込んでパースする．

@param  fn  読み込むファイル名
@param  num  0 配列を処理しない．高速．@n
             1 配列を処するが，配列の中の JSONデータは処理しない．@n
             2 配列の中の { } を処理する．@n
             N 配列処理 + 再帰処理 の段数．
@return JSONデータを格納した tJsonのアンカーへのポインタ 
*/
tJson*  json_parse_file(const char* fn, int num)
{
    tJson* json = NULL;
    Buffer buf;

    buf = read_Buffer_file(fn);
    if (buf.buf!=NULL) {
        json = json_parse((char*)(buf.buf), num);
        free_Buffer(&buf);
    }

    return json;
}


/**
void  json_set_str_val(tJson* json, const char* val)

json ノードに文字列の属性値(value)を設定する．

@param  json  対象のノード．配列または {} のノード（JSON_BRACKET_NODE）の場合は，その最初の子を対象とする．NULL なら何もしない
@param  val   設定する文字列．" で囲まれていない場合は " を補う．文字列の中のエスケープは行わない
*/
void  json_set_str_val(tJson* json, const char* val)
{
    if (json==NULL || val==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }

    Buffer buf = init_Buffer();
    if (val[0]!='"') {
        buf = make_Buffer((int)strlen(val) + 3); // " + " + \0
        copy_s2Buffer("\"", &buf);
        cat_s2Buffer(val, &buf);
    }
    else {
        buf = make_Buffer_bystr(val);
    }
    if (buf.buf==NULL) return;
    if (buf.vldsz<2 || buf.buf[buf.vldsz-1]!='"') {
        cat_s2Buffer("\"", &buf);
    }

    copy_Buffer(&buf, &(json->ldat.val));
    json->ldat.lv = JSON_VALUE_STR;
    free_Buffer(&buf);

    return;
}


/**
void  json_set_int_val(tJson* json, int val)

json ノードに整数の属性値(value)を設定する．

@param  json  対象のノード．配列または {} のノード（JSON_BRACKET_NODE）の場合は，その最初の子を対象とする．NULL なら何もしない
@param  val   設定する値
*/
void  json_set_int_val(tJson* json, int val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }

    copy_i2Buffer(val, &(json->ldat.val));
    json->ldat.lv = JSON_VALUE_INT;
    return;
}


/**
void  json_set_uint_val(tJson* json, unsigned int val)

json ノードに符号無し整数の属性値(value)を設定する．@n
json_set_int_val() では INT_MAX を越える値が負の数になるので，glb の byteLength (2GiB 以上) などに使用する．

@param  json  対象のノード．配列または {} のノード（JSON_BRACKET_NODE）の場合は，その最初の子を対象とする．NULL なら何もしない
@param  val   設定する値
*/
void  json_set_uint_val(tJson* json, unsigned int val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }

    char num[LEN_INT];
    snprintf(num, LEN_INT-1, "%u", val);
    copy_s2Buffer(num, &(json->ldat.val));
    json->ldat.lv = JSON_VALUE_INT;
    return;
}


/**
int  json_set_uint_val_checked(tJson* json, unsigned int val)

json_set_uint_val() と同じく json ノードに符号無し整数の属性値(value)を設定する．設定の成否を返す．@n
json_set_uint_val() は値の確保の失敗を返せない (void) ので，失敗を検出する必要がある場合 (glb の byteLength など) はこちらを使う．

@param  json  対象のノード．JSON_BRACKET_NODE の場合は最初の子を対象とする
@param  val   設定する値
@retval TRUE   設定した．
@retval FALSE  json が NULL（又は JSON_BRACKET_NODE で子が無い），又は値を確保できない．値と値の種類は変更しない．
*/
int  json_set_uint_val_checked(tJson* json, unsigned int val)
{
    if (json==NULL) return FALSE;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return FALSE;
    }

    char num[LEN_INT];
    snprintf(num, LEN_INT-1, "%u", val);
    if (copy_s2Buffer(num, &(json->ldat.val))<0) return FALSE;      // copy_b2Buffer() は失敗時に値を変更しない
    json->ldat.lv = JSON_VALUE_INT;
    return TRUE;
}


/**
void  json_set_real_val(tJson* json, float val)

json ノードに実数(float) の属性値(value)を設定する．

@param  json  対象のノード．配列または {} のノード（JSON_BRACKET_NODE）の場合は，その最初の子を対象とする．NULL なら何もしない
@param  val   設定する値
*/
void  json_set_real_val(tJson* json, float val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }

    copy_r2Buffer(val, &(json->ldat.val));
    json->ldat.lv = JSON_VALUE_REAL;
    return;
}


/**
void  json_copy_val(tJson* f_json, tJson* t_json)

JSON ノードの f_json から t_json へ属性値をコピーする．

@param  f_json  コピー元のノード．JSON_BRACKET_NODE の場合は最初の子を対象とする
@param  t_json  コピー先のノード．JSON_BRACKET_NODE の場合は最初の子を対象とする
*/
void  json_copy_val(tJson* f_json, tJson* t_json)
{
    if (f_json==NULL || t_json==NULL) return;
    if (f_json->ldat.id==JSON_BRACKET_NODE) {
        f_json = f_json->next;
        if (f_json==NULL) return;
    }
    if (t_json->ldat.id==JSON_BRACKET_NODE) {
        t_json = t_json->next;
        if (t_json==NULL) return;
    }

    t_json->ldat.lv = f_json->ldat.lv;
    copy_Buffer(&(f_json->ldat.val), &(t_json->ldat.val));

    return;
}


/**
void  json_copy_data(tJson* f_json, tJson* t_json)

JSON ノードの f_json から t_json へ属性名と属性値をコピーする．

@param  f_json  コピー元のノード．JSON_BRACKET_NODE の場合は最初の子を対象とする
@param  t_json  コピー先のノード．JSON_BRACKET_NODE の場合は最初の子を対象とする．ノードの種類も置き換える
*/
void  json_copy_data(tJson* f_json, tJson* t_json)
{
    if (f_json==NULL || t_json==NULL) return;
    if (f_json->ldat.id==JSON_BRACKET_NODE) {
        f_json = f_json->next;
        if (f_json==NULL) return;
    }
    if (t_json->ldat.id==JSON_BRACKET_NODE) {
        t_json = t_json->next;
        if (t_json==NULL) return;
    }

    t_json->ldat.id = f_json->ldat.id;
    t_json->ldat.lv = f_json->ldat.lv;
    copy_Buffer(&(f_json->ldat.key), &(t_json->ldat.key));
    copy_Buffer(&(f_json->ldat.val), &(t_json->ldat.val));

    return;
}


/**
void  json_insert_child(tJson* parent, tJson* child)

json ツリー parent に json ツリー child のノードを挿入する．

取り消し 2025/05/13
    誤: ANCHORノードは処理しない．ANCHORが有る場合は，これを呼び出す前に処理すること．
    正: ANCHORノードは関数内で処理する．

parent が 単独の{ または 属性がOBJECTのノード の場合
   child の { は破棄されて，それ以下のノードが parent の子（姉妹）として結合される．
   child そのものは破棄される．

parent が [ の場合
   child はそのまま配列の要素として追加される．

parent がそれ外の場合
   何の処理も行われない．

@param  parent  追加先のノード（{}，値が {} のノード，または配列）
@param  child   追加するツリー．先頭は { または [ のノードであること．追加に成功すると parent の一部になり，parent が {} の場合は child のノード自体は解放される
@return 追加したノード．parent が {} の場合は最後に追加した子，配列の場合は child．追加できない場合（child に子が無い場合を含む）は NULL
*/
tJson*  json_insert_child(tJson* parent, tJson* child)
{
    if (child!=NULL  && child->ldat.id ==JSON_ANCHOR_NODE) child  = child->next;
    if (parent!=NULL && parent->ldat.id==JSON_ANCHOR_NODE) parent = parent->next;
    if (parent==NULL || child ==NULL) return NULL;
    if (parent->ldat.id!=JSON_BRACKET_NODE && parent->ldat.lv!=JSON_VALUE_OBJ && parent->ldat.id!=JSON_ARRAY_NODE) return NULL;
    if (child->ldat.id !=JSON_BRACKET_NODE) return NULL;
    
    tJson* ret = NULL;
    //if (parent->ldat.id==JSON_BRACKET_NODE) {
    if (parent->ldat.id==JSON_BRACKET_NODE || parent->ldat.lv==JSON_VALUE_OBJ) {
        // add_tTree() は cp の姉妹ノードもすべて追加するので，1回だけ呼ぶ．
        // （姉妹毎に呼ぶと，子が 2個以上の場合に姉妹のリストが循環する）
        tJson* cp = child->next;
        if (cp!=NULL) {
            add_tTree(parent, cp);
            ret = parent->yngr;
        }
        clear_tList_data(&child->ldat);
        free(child);
    }
    else if (parent->ldat.id==JSON_ARRAY_NODE) {
        add_tTree(parent, child);
        ret = child;
    }

    return ret;
}


/**
tJson*  _json_insert_parsed_tree(tJson* parent, tJson* jcld)

json_parse() の結果（一時ツリー）を json_insert_child() で parent に挿入する．
json_insert_parse()，json_append_obj_key()，json_append_array_key() の共通処理．

jcld は json_parse() の戻り値．完全にパースできた場合はアンカー，不完全な入力（値の欠損，閉じ括弧の欠損など）の
場合は途中のノードを指す．挿入の対象は，アンカーの場合はその直下のノード，途中のノードの場合は jcld 自身で，
どちらもその姉妹を含めて従来と同じものを json_insert_child() に渡す．
一時ツリーのうち挿入されなかった部分（アンカー，不完全な入力で残った上位のノード，parent が { の場合の挿入されない姉妹，
挿入できない組み合わせの場合の全体）は，この関数内で解放する．parent 側のツリーは解放しない．

@return json_insert_child() の戻り値．挿入できない場合は NULL
*/
static tJson*  _json_insert_parsed_tree(tJson* parent, tJson* jcld)
{
    if (jcld==NULL) return NULL;

    // 一時ツリーの根（通常はアンカー）．不完全な入力の場合も根まで遡る．
    tJson* top = jcld;
    while (top->prev!=NULL) top = top->prev;
    if (jcld->ldat.id==JSON_ANCHOR_NODE) jcld = jcld->next;

    // 挿入の対象（jcld とその姉妹）を一時ツリーから切り離し，残り（top 以下）を解放する．
    int del_top = (jcld==NULL || jcld->prev!=NULL);
    if (jcld!=NULL && jcld->prev!=NULL) {
        tJson* pp = jcld->prev;
        pp->next = NULL;
        pp->yngr = NULL;
        pp->num  = 0;
        tJson* ss = jcld;
        while (ss->esis!=NULL) ss = ss->esis;
        while (ss!=NULL) {
            ss->prev = NULL;
            ss = ss->ysis;
        }
    }
    if (del_top) del_json(&top);
    if (jcld==NULL) return NULL;

    // json_insert_child() が挿入できる組み合わせか（json_insert_child() と同じ条件）．できなければ全体を解放する．
    tJson* pt = parent;
    if (pt!=NULL && pt->ldat.id==JSON_ANCHOR_NODE) pt = pt->next;
    if (pt==NULL || jcld->ldat.id!=JSON_BRACKET_NODE ||
        (pt->ldat.id!=JSON_BRACKET_NODE && pt->ldat.lv!=JSON_VALUE_OBJ && pt->ldat.id!=JSON_ARRAY_NODE)) {
        del_sisters_children_tTree(&jcld);
        return NULL;
    }

    // parent が { の場合，json_insert_child() は jcld の子だけを使って jcld を解放し，jcld の姉妹は使わない．
    // 姉妹は先に切り離しておき，挿入の後で解放する．parent が [ の場合は姉妹も挿入される（従来どおり）．
    tJson* rest = NULL;
    if (pt->ldat.id==JSON_BRACKET_NODE || pt->ldat.lv==JSON_VALUE_OBJ) {
        tJson* es = jcld->esis;
        tJson* ys = jcld->ysis;
        if (es!=NULL) es->ysis = ys;
        if (ys!=NULL) ys->esis = es;
        jcld->esis = NULL;
        jcld->ysis = NULL;
        rest = (es!=NULL) ? es : ys;
    }

    tJson* ret = json_insert_child(parent, jcld);
    if (rest!=NULL) del_sisters_children_tTree(&rest);

    return ret;
}


/**
int  _json_parsed_ok(tJson* jcld)

json_parse() の結果が完全にパースできたもの（アンカーで state が JBXL_JSON_PARSED）か．
そうでない場合（確保失敗 (JBXL_MALLOC_ERROR) 等で途中のノードが返った場合を含む）は，一時ツリー全体を解放して FALSE を返す．
*/
static int  _json_parsed_ok(tJson* jcld)
{
    if (jcld==NULL) return FALSE;
    if (jcld->ldat.id==JSON_ANCHOR_NODE && jcld->state==JBXL_JSON_PARSED) return TRUE;

    tJson* top = jcld;
    while (top->prev!=NULL) top = top->prev;
    del_json(&top);
    return FALSE;
}


/**
int  _json_make_key_str(Buffer* buf, const char* key, const char* tail)

{"key"@<tail@>} の文字列を buf に作る（key が " で囲まれていない場合は " で囲む）．
確保に失敗した場合は FALSE（buf は解放済み）．以前は確保失敗を無視して，空のキー等の別の文字列をパースしていた．
*/
static int  _json_make_key_str(Buffer* buf, const char* key, const char* tail)
{
    *buf = make_Buffer_str("{");
    if (buf->buf==NULL) return FALSE;

    int ok = TRUE;
    size_t klen = strlen(key);
    if (klen==0 || key[0]!='"')       ok = ok && cat_s2Buffer("\"", buf)>=0;
    ok = ok && cat_s2Buffer(key, buf)>=0;
    if (klen<2 || key[klen-1]!='"')   ok = ok && cat_s2Buffer("\"", buf)>=0;
    ok = ok && cat_s2Buffer(tail, buf)>=0;
    if (!ok) free_Buffer(buf);
    return ok;
}


/**
tJson*  json_insert_parse_strict(tJson* json, const char* str)

json_insert_parse() と同じだが，str を完全にパースできた場合（json_parse() の state が JBXL_JSON_PARSED）だけ json に繋げる．
不完全な入力，確保失敗等でパースが途中で終わった場合は，何も繋げずに NULL を返す（json_insert_parse() は途中までの内容を繋げる）．

@param  json  追加先のノード
@param  str   追加する JSON の文字列
@return json_insert_parse() と同じ．失敗した場合は NULL
*/
tJson*  json_insert_parse_strict(tJson* json, const char* str)
{
    if (str==NULL || json==NULL) return NULL;
    if (json->ldat.id==JSON_ANCHOR_NODE) json = json->next;
    if (json==NULL) return NULL;

    tJson* jcld = json_parse(str, 99);
    if (!_json_parsed_ok(jcld)) return NULL;
    return _json_insert_parsed_tree(json, jcld);
}


/**
tJson*  json_insert_parse(tJson* json, const char* str)

str をパースして json に繋げる．str は { または [ で始まる必要がある．
パースで作った一時ツリーのうち，json に繋がなかった部分（アンカー等）はこの関数内で解放する．

@param  json  追加先のノード．ANCHOR の場合は最初の子を対象とする
@param  str   追加する JSON の文字列
@return 追加したノード（json_insert_child() の戻り値）．引数が NULL，または追加できない場合は NULL
*/
tJson*  json_insert_parse(tJson* json, const char* str)
{
    if (str==NULL || json==NULL) return NULL;
    if (json->ldat.id==JSON_ANCHOR_NODE) json = json->next;
    if (json==NULL) return NULL;

    tJson* jcld = json_parse(str, 99);
    jcld = _json_insert_parsed_tree(json, jcld);

    return jcld;
}


/**
tJson*  json_append_obj_key(tJson* json, const char* key)

json ツリー json に 属性名 key を持つオブジェクトノード "key":{} を追加する．

@param  json  追加先のノード
@param  key   属性名
@return 追加したノードへのポインタ．失敗した場合は NULL
*/
tJson*  json_append_obj_key(tJson* json, const char* key)
{
    if (key==NULL || json==NULL) return NULL;
    if (json->ldat.id==JSON_ANCHOR_NODE) json = json->next;
    if (json==NULL) return NULL;
    
    Buffer buf;
    if (!_json_make_key_str(&buf, key, ":{}}")) return NULL;     // 確保失敗

    tJson* jcld = json_parse((char*)buf.buf, 1);
    free_Buffer(&buf);
    if (!_json_parsed_ok(jcld)) return NULL;                    // 確保失敗等でパースが途中で終わった

    jcld = _json_insert_parsed_tree(json, jcld);    // 繋がなかった一時ツリーは解放される
    if (jcld==NULL) return NULL;
    if (jcld->ldat.id==JSON_BRACKET_NODE) jcld = jcld->next;

    return jcld;
}


/**
tJson*  json_append_array_key(tJson* json, const char* key)

json ツリー json に 属性名 key を持つ配列ノード "key":[] を追加する．

@param  json  追加先のノード
@param  key   属性名
@return 追加したノードへのポインタ．失敗した場合は NULL
*/
tJson*  json_append_array_key(tJson* json, const char* key)
{
    if (key==NULL || json==NULL) return NULL;
    if (json->ldat.id==JSON_ANCHOR_NODE) json = json->next;
    if (json==NULL) return NULL;

    Buffer buf;
    if (!_json_make_key_str(&buf, key, ":[]}")) return NULL;     // 確保失敗

    tJson* jcld = json_parse((char*)buf.buf, 1);
    free_Buffer(&buf);
    if (!_json_parsed_ok(jcld)) return NULL;                    // 確保失敗等でパースが途中で終わった

    jcld = _json_insert_parsed_tree(json, jcld);    // 繋がなかった一時ツリーは解放される
    if (jcld==NULL) return NULL;
    if (jcld->ldat.id==JSON_BRACKET_NODE) jcld = jcld->next;

    return jcld;
}


/**
void  json_append_obj_str_val(tJson* json, const char* key, const char* val)

{} の要素として key:val（valは文字列）を追加する．

@param  json  追加先の {} のノード，または値が {} のノード．そうでない場合は最初の子を調べ，それも違う場合は何もしない
@param  key   属性名
@param  val   文字列．" で囲まれていない場合は " を補う．NULL の場合は null を追加する
*/
void  json_append_obj_str_val(tJson* json, const char* key, const char* val)
{
    if (json==NULL) return;
    if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) {
        json = json->next;
        if (json==NULL) return;
        if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) return;
    }

    if (val!=NULL) {
        int len = (int)strlen(val);
        Buffer val_buf = make_Buffer(len + 4);  // \" + \" + \0 + 予備
        if (len==0 || val[0]!='"') cat_s2Buffer("\"", &val_buf);
        cat_s2Buffer(val, &val_buf);
        if (len<2 || val[len-1]!='"') cat_s2Buffer("\"", &val_buf);
        //
        add_tTree_node_bystr(json, JSON_DATA_NODE, JSON_VALUE_STR, key, (char*)val_buf.buf, NULL, 0);
        free_Buffer(&val_buf);
    }
    else {
        add_tTree_node_bystr(json, JSON_DATA_NODE, JSON_VALUE_NULL, key, NULL, NULL, 0);
    }
    return;
}


/**
void  json_append_obj_int_val(tJson* json, const char* key, int val)

{} の要素として key:val（valは整数）を追加する．

@param  json  追加先の {} のノード，または値が {} のノード．そうでない場合は最初の子を調べ，それも違う場合は何もしない
@param  key   属性名
@param  val   値
*/
void  json_append_obj_int_val(tJson* json, const char* key, int val)
{
    if (json==NULL) return;
    if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) {
        json = json->next;
        if (json==NULL) return;
        if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) return;
    }

    Buffer val_buf = make_Buffer(LEN_INT + 1);
    copy_i2Buffer(val, &val_buf);
    add_tTree_node_bystr(json, JSON_DATA_NODE, JSON_VALUE_INT, key, (char*)val_buf.buf, NULL, 0);

    free_Buffer(&val_buf);
    return;
}


/**
void  json_append_obj_real_val(tJson* json, const char* key, float val)

{} の要素として key:val（valは実数）を追加する．

@param  json  追加先の {} のノード，または値が {} のノード．そうでない場合は最初の子を調べ，それも違う場合は何もしない
@param  key   属性名
@param  val   値
*/
void  json_append_obj_real_val(tJson* json, const char* key, float val)
{
    if (json==NULL) return;
    if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) {
        json = json->next;
        if (json==NULL) return;
        if (json->ldat.id!=JSON_BRACKET_NODE && json->ldat.lv!=JSON_VALUE_OBJ) return;
    }

    Buffer val_buf = make_Buffer(LEN_REAL + 1);
    copy_r2Buffer(val, &val_buf);
    add_tTree_node_bystr(json, JSON_DATA_NODE, JSON_VALUE_REAL, key, (char*)val_buf.buf, NULL, 0);

    free_Buffer(&val_buf);
    return;
}


/**
void  json_append_array_str_val(tJson* json, const char* val)

配列 [] の要素として 文字列 val を追加する．

@param  json  追加先の配列 [] のノード．{} のノードの場合は最初の子を対象とする．配列でない場合は何もしない
@param  val   文字列．" で囲まれていない場合は " を補う．NULL の場合は null を追加する
*/
void  json_append_array_str_val(tJson* json, const char* val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }
    if (json->ldat.id!=JSON_ARRAY_NODE) return;

    if (val!=NULL) {
        int len = (int)strlen(val);
        Buffer val_buf = make_Buffer(len + 4);  // \" + \" + \0 + 予備
        if (len==0 || val[0]!='"') cat_s2Buffer("\"", &val_buf);
        cat_s2Buffer(val, &val_buf);
        if (len<2 || val[len-1]!='"') cat_s2Buffer("\"", &val_buf);
        add_tTree_node_bystr(json, JSON_ARRAY_VALUE_NODE, JSON_VALUE_STR, "ARRAY_VALUE", (char*)val_buf.buf, NULL, 0);
        free_Buffer(&val_buf);
    }
    else {
        add_tTree_node_bystr(json, JSON_ARRAY_VALUE_NODE, JSON_VALUE_NULL, "ARRAY_VALUE", NULL, NULL, 0);
    }
    return;
}


/**
void  json_append_array_int_val(tJson* json, int val)

配列 [] の要素として 整数 val を追加する．

@param  json  追加先の配列 [] のノード．{} のノードの場合は最初の子を対象とする．配列でない場合は何もしない
@param  val   値
*/
void  json_append_array_int_val(tJson* json, int val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }
    if (json->ldat.id!=JSON_ARRAY_NODE) return;

    Buffer val_buf = make_Buffer(LEN_INT + 1);
    copy_i2Buffer(val, &val_buf);
    add_tTree_node_bystr(json, JSON_ARRAY_VALUE_NODE, JSON_VALUE_INT, "ARRAY_VALUE", (char*)val_buf.buf, NULL, 0);

    free_Buffer(&val_buf);
    return;
}


/**
void  json_append_array_real_val(tJson* json, float val)

配列 [] の要素として 実数 val を追加する．

@param  json  追加先の配列 [] のノード．{} のノードの場合は最初の子を対象とする．配列でない場合は何もしない
@param  val   値
*/
void  json_append_array_real_val(tJson* json, float val)
{
    if (json==NULL) return;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return;
    }
    if (json->ldat.id!=JSON_ARRAY_NODE) return;

    Buffer val_buf = make_Buffer(LEN_REAL + 1);
    copy_r2Buffer(val, &val_buf);
    add_tTree_node_bystr(json, JSON_ARRAY_VALUE_NODE, JSON_VALUE_REAL, "ARRAY_VALUE", (char*)val_buf.buf, NULL, 0);

    free_Buffer(&val_buf);
    return;
}


/**
int  json_snprint_real(char* buf, int len, double val, int prec)

実数 val を JSON の数値の文字列にして buf に格納する．書式は snprint_real() と同じ ("%.*g"，小数点は '.')．@n
JSON は NaN と無限大を表せないので，有限でない値はエラーにする．

@param[out] buf   文字列の格納先
@param      len   buf の大きさ（バイト）
@param      val   変換する値
@param      prec  有効桁数
@retval 0以上             文字列の長さ．
@retval JBXL_ARGS_ERROR   buf が NULL，len か prec が範囲外，又は val が有限でない．
@retval JBXL_ERROR        書式化に失敗した，又は buf が小さい．
*/
int  json_snprint_real(char* buf, int len, double val, int prec)
{
    return snprint_real(buf, len, val, prec);
}


/**
tJson*  json_append_array_real_val_prec(tJson* json, double val, int prec)

配列 [] の要素として 実数 val を有効桁数 prec で追加する（json_snprint_real() を参照）．@n
json_append_array_real_val() は "%f" (小数点以下 6桁) で出力するので，小さな値や float の精度が必要な値には，この関数を使う．

@param  json  配列のノード ("key":[] 又は []).
@param  val   追加する値．有限であること．
@param  prec  有効桁数 (1〜17)．float の値は 9，double の値は 17 で元の値に戻せる．

@return 追加したノード．
@retval NULL  json が配列でない，val が有限でない，prec が範囲外，又はメモリを確保できない．json は変更しない．
*/
tJson*  json_append_array_real_val_prec(tJson* json, double val, int prec)
{
    if (json==NULL) return NULL;
    if (json->ldat.id==JSON_BRACKET_NODE) {
        json = json->next;
        if (json==NULL) return NULL;
    }
    if (json->ldat.id!=JSON_ARRAY_NODE) return NULL;

    char num[LEN_REAL*2];
    if (json_snprint_real(num, (int)sizeof(num), val, prec)<0) return NULL;
    return add_tTree_node_bystr(json, JSON_ARRAY_VALUE_NODE, JSON_VALUE_REAL, "ARRAY_VALUE", num, NULL, 0);
}


/**
tJson*   join_json(tJson* parent, tJson** child)

parent の子として child そのものを 直接結合する(add_tTreeを使用)．
child の TOPが ANCHORノードまたは JSON_TEMP_NODE の場合，そのノードは削除され，*child は書き換えられる．

@param       parent  結合対象の JSONノード
@param[in,out]   child   結合するJSONノード
@n                   child のTOPがANCHOR または JSON_TEMP_NODE の場合，そのノードを削除したjsonツリーのTOP.
@return      結合結果の JSON Treeの TOP
*/
tJson*   join_json(tJson* parent, tJson** child)
{
    if (child==NULL || *child==NULL) return parent;
    if (parent==NULL) return *child;            // この場合 ANCHOR, TEMP_NODE はそのまま

    if ((*child)->ldat.id==JSON_ANCHOR_NODE || (*child)->ldat.id==JSON_TEMP_NODE) {  // 子として繋げる場合，ANCHOR, TEMP_NODE は削除
        tJson* jtmp = (*child)->next;
        del_json_node(child);                   // ANCHOR, TEMP_NODE を削除してつめる．
        *child = jtmp;
    }

    add_tTree(parent, *child); 

    return parent;
}



/////////////////////////////////////////////////////////////////////////////////////////////
// Search

/**
tJson*  search_top_bracket_json(tJson* pp, int nn)

ツリーが複数のルート(TOP)を持つ場合（state==JBXL_JSON_MULTI_ROOT），指定された順番のTOPへのポインタを返す．

@param   pp 検索するツリーの一部へのポインタ（同じ階層の先頭まで戻ってから探す）．
@param   nn 何番目のTOPを返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったノードへのポインタ．見つからない場合は，NULL
*/
tJson*  search_top_bracket_json(tJson* pp, int nn)
{
    if (pp==NULL) return NULL;
    if (nn<=0) nn = 1;

    while (pp->prev!=NULL) pp = pp->prev;

    if (pp->ldat.id==JSON_ANCHOR_NODE) {
        pp = pp->next;
    }
    if (pp==NULL) return NULL;
    if (pp->ldat.id==JSON_BRACKET_NODE) {
        while(pp->esis!=NULL) pp = pp->esis;
    }
    else {
        return NULL;
    }

    int i = 1;
    while (i<nn && pp!=NULL) {
        pp = pp->ysis;
        i++;
    }

    return pp;
}


/**
tJson*  search_key_json(tJson* pp, const char* key, int needval, int nn)

pp が指すノード以下で，名前（属性名）が key である nn番目のノードへのポインタを返す．@n
needval が TRUE の場合は，値（属性値）を持っている場合のみカウントする．
pp の姉妹ノードは探索しない．

@param   pp   探索を開始するノード．ppがオブジェクト要素（JSON_VALUE_OBJ）なら，次のノードから探索する．
@param   key  探索するノード名．
@param   needval  TRUE の場合，ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
@param   nn   一致するノード内，何番目を返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったノードへのポインタ．見つからない場合は，NULL
*/
tJson*  search_key_json(tJson* pp, const char* key, int needval, int nn)
{
    if (pp==NULL || key==NULL) return NULL;
    if (nn<=0) nn = 1;

    // 開始ノードのチェック
    if (!(pp->ldat.lv==JSON_VALUE_OBJ && needval)){
        nn = _json_check_node_bykey(pp, key, needval, nn);
    }
    if (nn<=0) return pp;
    // 子ノード
    if (nn>0 && pp->next!=NULL) {
        pp = _search_key_json(pp->next, key, needval, &nn);
    }
    else return NULL;

    return pp; 
}


/**
tJson*   search_sister_json(tJson* pp, int nn)

nn個先の sister ノードを返す．正数の場合は younger sister，負数の場合は elder sister を検索する．

@param   pp   探索を開始するノード．
@param   nn   何個先の sister かを指定する．正数の場合は younger sister，負数の場合は elder sister．
@return  sister ノードへのポインタ．存在しない場合は NULL
*/

tJson*   search_sister_json(tJson* pp, int nn)
{
    if (pp==NULL) return NULL;

    if (nn>0) {
        int i = 0;
        while (pp!=NULL && i<nn) {
            pp = pp->ysis;
            i++;
        }
    }
    else if (nn<0) {
        nn = -nn;
        int i = 0;
        while (pp!=NULL && i<nn) {
            pp = pp->esis;
            i++;
        }
    }
    return pp;
}


/**
tJson*  search_key_child_json(tJson* pp, const char* key, int needval)

pp が指すノードの子（の姉妹）で，名前（属性名）が key であるノードへのポインタを返す．
探索対象は探索を開始した子の姉妹ノードのみ．
needval が TRUE の場合は，値（属性値）を持っている場合のみカウントする．

@param   pp   探索を開始するノード．
@param   key  探索するノード名．
@param   needval  TRUE の場合，ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
@return  見つかったノードへのポインタ．見つからない場合は NULL
*/
tJson*  search_key_child_json(tJson* pp, const char* key, int needval)
{
    if (pp!=NULL && pp->ldat.id==JSON_ANCHOR_NODE) pp = pp->next;
    if (pp==NULL || pp->next==NULL) return NULL;

    tJson* json = search_key_sister_json(pp->next, key, needval);

    return json;
}


/**
tJson*  search_key_sister_json(tJson* pp, const char* key, int needval)

pp が指すノードの姉妹で，名前（属性名）が key であるノードへのポインタを返す．
探索対象は探索を開始した姉妹ノードのみ．
needval が TRUE の場合は，値（属性値）を持っている場合のみカウントする．

@param   pp   探索を開始するノード．
@param   key  探索するノード名．
@param   needval  TRUE の場合，ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
@return  見つかったノードへのポインタ．見つからない場合は，NULL
*/
tJson*  search_key_sister_json(tJson* pp, const char* key, int needval)
{
    if (pp==NULL || key==NULL) return NULL;
    while(pp->esis!=NULL) pp = pp->esis;

    while(pp!=NULL) {
        int nn = _json_check_node_bykey(pp, key, needval, 1);
        if (nn==0) return pp;
        pp = pp->ysis;
    }
    
    return NULL; 
}


/**
tJson*  search_key_json_obj(tJson* pp, const char* key, int nn)

pp が指すノード以下で，名前（属性名）が key である nn番目のオブジェクトノード(JSON_VALUE_OBJ)へのポインタを返す．
pp の姉妹ノードは探索しない．
search_key_json() よりは少し早い．たぶん．

@param   pp   探索を開始するノード．
@param   key  探索するノード名．
@param   nn   一致するノード内，何番目を返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったオブジェクトノードへのポインタ．見つからない場合は，NULL
*/
tJson*  search_key_json_obj(tJson* pp, const char* key, int nn)
{
    if (pp==NULL || key==NULL) return NULL;
    if (nn<=0) nn = 1;

    // 開始ノードのチェック
    if (pp->ldat.lv==JSON_VALUE_OBJ) {
        nn = _json_check_node_bykey(pp, key, FALSE, nn);
    }
    if (nn==0) return pp;

    // 子ノード
    if (pp->next!=NULL) {
        pp = _search_key_json_obj(pp->next, key, &nn);
    }
    else return NULL;

    return pp; 
}


/**
tJson*  search_double_key_json(tJson* pp, const char* key1, const char* key2, int needval)

key1 -> key2 の親子関係を持つ，key2ノードのポインタを返す．

@param   pp    探索を開始するノード．
@param   key1  探索するノード名．
@param   key2  探索するノード名．
@param   needval  TRUEの時，ky2 ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
@return  見つかったノードへのポインタ．見つからない場合は，NULL
*/
tJson*  search_double_key_json(tJson* pp, const char* key1, const char* key2, int needval)
{
    if (pp==NULL || key1==NULL || key2==NULL) return NULL;

    pp = search_key_json_obj(pp, key1, 1);
    if (pp==NULL) return NULL;

    if (pp->next!=NULL) {
        pp = search_key_json(pp, key2, needval, 1);
    }
    else return NULL;

    return pp; 
}


/*
tJson*  _search_key_json(tJson* pp, const char* key, int needval, int* nn)

search_key_json() の補助関数
pp が指すノード以下で，名前（属性名）が key である nn番目のノードへのポインタを返す．@n
needval が TRUE の場合は，値（属性値）を持っている場合のみカウントする．
search_key_json() との違いは pp の姉妹ノードも探索することである．

@param   pp   探索を開始するノード．ppがオブジェクト要素（JSON_VALUE_OBJ）なら，次のノードから探索する．
@param   key  探索するノード名．
@param   needval  TRUE の場合，ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
@param   nn   一致するノード内，何番目を返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったノードへのポインタ．見つからない場合は，NULL
*/
tJson*  _search_key_json(tJson* pp, const char* key, int needval, int* nn)
{
    while(pp->esis!=NULL) pp = pp->esis;
    tJson* esis = pp;

    while(pp!=NULL) {
        *nn = _json_check_node_bykey(pp, key, needval, *nn);
        if ((*nn)<=0) return pp;
        pp = pp->ysis;
    }

    // 子ノード
    pp = esis;
    while(pp!=NULL) {
        if (pp->next!=NULL) {
            tJson* json = _search_key_json(pp->next, key, needval, nn);
            if (json!=NULL) return json;
        }
        pp = pp->ysis;
    }
    
    return NULL; 
}

 
/*
tJson*  _search_key_json_obj(tJson* pp, const char* key, int* nn)

search_key_json_obj() の補助関数
pp が指すノード以下で，名前（属性名）が key である nn番目のオブジェクトノードへのポインタを返す．
pp の姉妹ノードは探索しない．
_search_key_json() よりは少し早い．たぶん．
search_key_json_obj() との違いは pp の姉妹ノードも探索することである．

@param   pp   探索を開始するノード．
@param   key  探索するノード名．
@param   nn   一致するノード内，何番目を返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったオブジェクトノードへのポインタ．見つからない場合は，NULL
*/
tJson*  _search_key_json_obj(tJson* pp, const char* key, int* nn)
{
    if (pp==NULL) return NULL;
    while(pp->esis!=NULL) pp = pp->esis;
    tJson* esis = pp;

    while(pp!=NULL) {
        if (pp->ldat.lv==JSON_VALUE_OBJ) {
            *nn = _json_check_node_bykey(pp, key, FALSE, *nn);
        }
        if ((*nn)<=0) return pp;
        pp = pp->ysis;
    }

    // 子ノード
    pp = esis;
    while(pp!=NULL) {
        if (pp->next!=NULL) {
            tJson* json = _search_key_json_obj(pp->next, key, nn);
            if (json!=NULL) return json;
        }
        pp = pp->ysis;
    }
    
    return NULL; 
}


/**
int  _json_check_node_bykey(tJson* pp, const char* key, int needval, int nn)

pp が指すノードの名前（属性名）が key である場合，nnを 1減算して返す．
needval が TRUE の場合は，値（属性値）を持っている場合のみ減算する．
*/
int  _json_check_node_bykey(tJson* pp, const char* key, int needval, int nn)
{
    if (pp->ldat.key.buf!=NULL) {
        if (!strcmp(key, (char*)pp->ldat.key.buf)) {
            if (needval) {
                unsigned char* pm = pp->ldat.val.buf;
                if (pm!=NULL) { 
                    if (!((pm[0]=='\'' && pm[1]=='\'') || (pm[0]=='"' && pm[1]=='"')) && pm[0]!='\0') nn--; 
                }
            }
            else {
                nn--;
            }
        }
    }
    return nn;
}


/**
tList*   search_all_node_strval_json(tJson* pp, const char* name, const char* val)

指定した条件に会う全てのノードへのポインタを，リスト（list->altp）に格納して返す．@n
検索条件は，属性名 name, 属性値 val ("name": "val") を持つノード．

@param   pp 検索する JSONデータ．
@param   name 属性名
@param   val  属性値
@return  検索結果を altp に格納した リスト．ldat.id は通し番号で，0から始まる．altp==NULL ならそこで終わり．
*/
tList*   search_all_node_strval_json(tJson* pp, const char* name, const char* val)
{
    if (name==NULL || val==NULL) return NULL;
    if (pp!=NULL && pp->ldat.id==JSON_ANCHOR_NODE) pp = pp->next;
    if (pp==NULL) return NULL;

    tList* list = new_json_node();
    if (list==NULL) return NULL;
    _search_all_node_strval_json(list, pp, name, val);

    return list;
}


tList*   _search_all_node_strval_json(tList* list, tJson* pp, const char* name, const char* val)
{
    while (pp->esis!=NULL) pp = pp->esis;
    do {
        if (pp->ldat.id==JSON_DATA_NODE || pp->ldat.id==JSON_ARRAY_VALUE_NODE) {
            if (pp->ldat.key.buf!=NULL && !strncasecmp(name, (char*)pp->ldat.key.buf, strlen(name))) {
                if (pp->ldat.lv==JSON_VALUE_STR && pp->ldat.val.buf!=NULL && pp->ldat.val.vldsz>0) {
                    if (!strncasecmp(val, (char*)(pp->ldat.val.buf+1), strlen(val))) {
                        list->altp = pp;
                        tList* temp = new_tList_node();
                        temp->ldat.id = list->ldat.id + 1;
                        add_tList_node(list, temp);
                        list = temp;
                    }
                }
            }
            else if (pp->ldat.lv==JSON_VALUE_OBJ) {
                if (pp->next!=NULL) {
                    list = _search_all_node_strval_json(list, pp->next, name, val);
                }
            }
        }
        else if (pp->ldat.id==JSON_BRACKET_NODE || pp->ldat.id==JSON_ARRAY_NODE) {
            if (pp->next!=NULL) {
                list = _search_all_node_strval_json(list, pp->next, name, val);
            }
        }
        pp = pp->ysis;
    } while (pp!=NULL);

    return list;
}


/**
Buffer  get_json_val(tJson* json)

ノード json の属性値を返す．前後が同じ引用符（" または '）で囲まれている場合は，引用符を除く．

@param  json  JSON のノード
@return 属性値を格納した Buffer．要 free_Buffer()．json が NULL または値が無い場合は buf==NULL の Buffer．
*/
Buffer  get_json_val(tJson* json)
{
    Buffer val = init_Buffer();

    if (json!=NULL && json->ldat.val.buf!=NULL) {
        char* pp = (char*)json->ldat.val.buf;
        int  len = (int)strlen(pp);
        if (len>=2 && (*pp=='\"' || *pp=='\'') && pp[len-1]==*pp) {
            val = set_Buffer(pp+1, len-2);      // 前後の引用符を削除
        }
        else {
            val = set_Buffer(pp, (int)strlen(pp));
        }
    }
    return val;
}


/**
Buffer  get_key_json_val(tJson* pp, const char* key, int nn)

pp が指すノード以下で，名前（属性名）が key である nn番目のノードへの属性値を返す．@n
属性値が文字列の場合，先頭と最後の " または ' は削除する．
pp の姉妹ノードは探索しない．

@param   pp   探索を開始するノード．ppがオブジェクト要素（JSON_VALUE_OBJ）なら，次のノードから探索する．
@param   key  探索するノード名．
@param   nn   一致するノード内，何番目を返すか指定する．nn<=0 は nn==1 とみなす．
@return  見つかったノードの属性値を格納した Buffer 変数．
*/
Buffer  get_key_json_val(tJson* pp, const char* key, int nn)
{
    tJson* json = search_key_json(pp, key, TRUE, nn);
    Buffer val  = get_json_val(json);

    return val;
}


/**
Buffer  get_key_sister_json_val(tJson* pp, const char* key)

pp が指すノードの姉妹で，名前（属性名）が key である nn番目のノードの属性値を返す．
探索対象は探索を開始した姉妹ノードのみ．
ノードが値（属性値）を持っていない場合は無視する．"", '' の場合も無視する．
属性値が文字列の場合，先頭と最後の " または ' は削除する．

@param   pp   探索を開始するノード．
@param   key  探索するノード名．
@return  見つかったノードの属性値を格納した Buffer 変数．
*/
Buffer  get_key_sister_json_val(tJson* pp, const char* key)
{
    tJson* json = search_key_sister_json(pp, key, TRUE);
    Buffer val  = get_json_val(json);

    return val;
}


/**
Buffer  get_double_key_json_val(tJson* pp, const char* key1, const char* key2)

key1 -> key2 の親子関係を持つ，key2ノードの属性値を返す．
属性値が文字列の場合，先頭と最後の " または ' は削除する．

@param   pp    探索を開始するノード．
@param   key1  探索するノード名．
@param   key2  探索するノード名．
@return  見つかったノードの属性値を格納した Buffer 変数．
*/
Buffer  get_double_key_json_val(tJson* pp, const char* key1, const char* key2)
{
    tJson* json = search_double_key_json(pp, key1, key2, TRUE);
    Buffer val  = get_json_val(json);

    return val;
}


/**
Buffer  get_Buffer_from_json(tJson* json)

JSON データのノード値の文字列をを含む Buffer変数を返す．
"" または '' で囲まれている場合は，その内部のデータ（"", ''の中味）の返す．

@param  json  対象のノード
@return 値の文字列のコピー．要 free_Buffer()．json が NULL，値が無い，配列の場合などは buf==NULL
*/
Buffer  get_Buffer_from_json(tJson* json)
{
    Buffer buf = init_Buffer();

    if (json==NULL) return buf;

    char* pp = (char*)json->ldat.val.buf;

    if (pp!=NULL && json->ldat.lv!=JSON_VALUE_ARRAY) {
        if (*pp=='\"' || *pp=='\'') {
            char* pt = (char*)&(json->ldat.val.buf[json->ldat.val.vldsz-1]);
            if (*pp==*pt) {
                pp++;
                char bkup = *pt;
                *pt = '\0';
                buf = make_Buffer_str(pp);
                *pt = bkup;
            }
        }
        else {
            buf = make_Buffer_str(pp);
        }
    }

    return buf;
}


/**
char*  get_string_from_json(tJson* json)

JSON データのノード値の文字列を返す．
"" または '' で囲まれている場合は，その内部のデータ（"", ''の中味）の返す．
要 free

@param  json  対象のノード
@return 値の文字列のコピー．json が NULL，または値が無い場合は NULL
*/
char*  get_string_from_json(tJson* json)
{
    if (json==NULL) return NULL;

    char* str = NULL;
    char* pp  = (char*)json->ldat.val.buf;

    if (pp!=NULL) {
        if (json->ldat.lv!=JSON_VALUE_ARRAY) {
            if (*pp=='\"' || *pp=='\'') {
                char* pt = (char*)&(json->ldat.val.buf[json->ldat.val.vldsz-1]);
                if (*pp==*pt) {
                    pp++;
                    char bkup = *pt;
                    *pt = '\0';
                    str = dup_str(pp);
                    *pt = bkup;
                }
            }
        }
        if (str==NULL) str = dup_str(pp);
    }

    return str;
}


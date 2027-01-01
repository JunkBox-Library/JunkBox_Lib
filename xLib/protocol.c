/**
@brief   HTTP や SIP などで使用される「キー: 値」形式のヘッダの解析，検索，変更，復元
@file
@author  Fumi.Iseki (C)
@date    2009/02/05

ヘッダと本文を tList に分解し，リストからヘッダや本文を組み立て直す．
*/

#include "protocol.h"


//////////////////////////////////////////////////////////////////////////////////////////////////////////
// Protocol Header
//

/**
tList*  get_protocol_header_list(Buffer buf, char deli, int fstline, int rcntnt)

buf内の プロトコルヘッダ（key'deli' data の形式）を分解してリストに格納する．'deli'は境界文字．
fstlineが TRUEの場合，ヘッダの一行目は HDLIST_FIRST_LINE_KEY のキーをつけてリストに格納する．

また，この関数はバッファリングなどは行わないので，ヘッダにコンテンツの最初の部分が紛れ込む可能性がある．
rcntntが TRUEの場合は，HDLIST_CONTENTS_KEY をキーにしてコンテンツをリストに格納する．FALSEの場合は無視．
コンテンツのサイズが大きく，順次読み込まれる場合，HDLIST_CONTENTS_KEYノードは複数生成される．

ヘッダの値が複数行になる場合，ヘッダ種別 HDLIST_CONTINUE として，次のノードに格納される．

@param  buf      ヘッダを格納した変数
@param  deli     ヘッダの見出し(Key)との境界文字．HTTPや SMTPでは ':'
@param  fstline  一行目を特別扱いにするか？ 一行目が key'deli' data の形式でないプロトコル用, ex) HTTP, SIP
@param  rcntnt   コンテンツも読むか？

@return ヘッダ情報を格納したリストへのポインタ．
*/
tList*  get_protocol_header_list(Buffer buf, char deli, int fstline, int rcntnt)
{
    tList* lp;

    if (buf.buf==NULL) return NULL;

    lp = get_protocol_header_list_seq(NULL, buf, deli, fstline, rcntnt);
    if (lp!=NULL) lp = find_tList_top(lp);

    return lp;
}


/**
Buffer  restore_protocol_header(tList* list, char* deli, int mode, int* hdsz)
 
リスト listに保存されたデータからヘッダデータを復元する．
mode==ON なら listに紛れ込んでいるコンテンツの内容も加えて返す．

get_protocol_header_list() の逆．

@param  list  プロトコルヘッダのリスト
@param      deli  キーと値の区切りの文字列．NULL は不可
@param      mode  ON: コンテンツの内容も加える
@param[out] hdsz  ヘッダ部（最後の空行を含む）の長さ（バイト）の格納先．NULL も可
@return 復元したデータ．要 free_Buffer()．失敗した場合は buf==NULL
*/
Buffer  restore_protocol_header(tList* list, char* deli, int mode, int* hdsz)
{
    if (hdsz!=NULL) *hdsz = 0;
    if (list==NULL || deli==NULL) return init_Buffer();

    int headers;
    Buffer buf = make_Buffer(RECVBUFSZ);
    if (buf.buf==NULL) return buf;
    for (; list!=NULL; list=list->next) {
        const char* key = (const char*)list->ldat.key.buf;
        Buffer* val = &list->ldat.val;
        if (key==NULL) goto failed;
        if (!strcmp(key, HDLIST_END_KEY)) break;
        if (!strcmp(key, HDLIST_CONTENTS_KEY)) break;
        if (!strcmp(key, HDLIST_FIRST_LINE_KEY)) {
            if (copy_Buffer(val, &buf)<0) goto failed;
        }
        else if (!strcmp(key, HDLIST_CONTINUE)) {
            if (cat_s2Buffer("\t", &buf)<0) goto failed;
            if (val->buf!=NULL && cat_Buffer(val, &buf)<0) goto failed;
        }
        else {
            if (cat_Buffer(&list->ldat.key, &buf)<0 || cat_s2Buffer(deli, &buf)<0) goto failed;
            if (val->buf!=NULL && cat_Buffer(val, &buf)<0) goto failed;
        }
        if (cat_s2Buffer("\r\n", &buf)<0) goto failed;
    }
    if (buf.vldsz>0 && cat_s2Buffer("\r\n", &buf)<0) goto failed;
    headers = buf.vldsz;

    if (mode==ON) {
        for (; list!=NULL; list=list->next) {
            if (list->ldat.key.buf!=NULL && !strcmp((char*)list->ldat.key.buf, HDLIST_CONTENTS_KEY) &&
                list->ldat.val.buf!=NULL && cat_Buffer(&list->ldat.val, &buf)<0) goto failed;
        }
    }
    if (hdsz!=NULL) *hdsz = headers;
    return buf;

failed:
    free_Buffer(&buf);
    buf.state = JBXL_ERROR;
    return buf;
}


/**
Buffer  restore_protocol_contents(tList* list)
 
リスト listに保存されたデータからコンテンツを復元する．

@param  list  プロトコルヘッダのリスト
@return 復元したコンテンツ．メモリ確保に失敗した場合は buf==NULL, state==JBXL_MALLOC_ERROR
*/
Buffer  restore_protocol_contents(tList* list)
{
    Buffer buf;
    tList* lp;
    int nn = 1;

    buf = make_Buffer(BUFSZ);
    if (buf.buf==NULL) {
        buf.state = JBXL_MALLOC_ERROR;
        return buf;
    }

    lp = strncmp_tList(list, (char*)HDLIST_CONTENTS_KEY, 0, nn);
    while (lp!=NULL && lp->ldat.val.buf!=NULL) {
        if (cat_Buffer(&(lp->ldat.val), &buf)<0) {
            free_Buffer(&buf);
            buf.state = JBXL_MALLOC_ERROR;
            return buf;
        }
        lp = strncmp_tList(list, (char*)HDLIST_CONTENTS_KEY, 0, ++nn);
    }

    return buf;
}


/**
void    set_protocol_contents(tList* list, Buffer contents)

コンテンツのノードの値を contents の複製で置き換える．
@param  list  プロトコルヘッダのリスト
@param  contents  設定するコンテンツ．複製して設定する
@attention プロトコルに依存するので，コンテンツサイズの再計算は行わない．
*/
void    set_protocol_contents(tList* list, Buffer contents)
{
    while (list!=NULL) {
        if (list->ldat.key.buf!=NULL && !strcmp((char*)list->ldat.key.buf, HDLIST_CONTENTS_KEY)) {
            free_Buffer(&list->ldat.val);
            list->ldat.val = dup_Buffer(contents);

            while (is_header_continue(list)) del_tList_node(&(list->next));
            break;
        }

        list = list->next;
    }

    return;
}


/**
tList*  get_protocol_header_list_seq(tList* lp, Buffer buf, char deli, int fstline, int rcntnt)

buf内の プロトコルヘッダ（key'deli' data の形式）を分解してリストに格納する．'deli'は境界文字．
シーケンシャルに随時呼び出すことが可能．@n
lp==NULL で状態（静的変数）がリセットされので，最初は lpを NULLにすること．

fstlineが TRUEの場合，ヘッダの一行目は HDLIST_FIRST_LINE_KEY のキーをつけてリストに格納する．

また，この関数はバッファリングなどは行わないので，ヘッダにコンテンツの最初の部分が紛れ込む可能性がある．
rcntntが TRUEの場合は，HDLIST_CONTENTS_KEY をキーにしてコンテンツをリストに格納する．FALSEの場合は無視．
コンテンツのサイズが大きく，順次読み込まれる場合，HDLIST_CONTENTS_KEYノードは複数生成される．

ヘッダの値が複数行になる場合，ヘッダ種別 HDLIST_CONTINUE として，次のノードに格納される．

lp!=NULL または fstlineがFALSE の場合は一行目の処理は行わない．

@param  lp       ヘッダ情報を格納するリストへのポインタ．
                 NULLの場合はリストが新しく作成される．NULLでない場合はそのリストにヘッダ情報が追加される．
@param  buf      ヘッダを格納した変数
@param  deli     ヘッダの見出し(Key)との境界文字．HTTPや SMTPでは ':'
@param  fstline  一行目を特別扱いにするか？ 一行目が key'deli' data の形式でないプロトコル用, ex) HTTP, SIP
@param  rcntnt   コンテンツも読むか？

@return 一番最後に作成したリストノードへのポインタ．
        リストのトップを得るには find_tList_top(tList* pp) を用いる．
@return buf.buf が NULL の場合，またはメモリ確保に失敗した場合は，その時点までに作成したノード
        （何も作成していなければ引数の lp）を返す．lp を NULL にして返すことはない．

@attention 状態はスレッドごとの静的変数（JBXL_THREAD_LOCAL）に保持する．別のスレッドでの解析とは干渉しないが，
           同じスレッドの中で複数の解析を交互に行うことはできない（lp==NULL で呼ぶと状態がリセットされる）．
           JBXL_THREAD_LOCAL に対応していない処理系では，従来どおりスレッドセーフではない．
@attention 行の途中までのデータは持ち越さない．buf が行の途中で終わっている場合，その行は途中までで登録され，
           次に渡したデータの先頭（行の残り）は新しいヘッダとして扱われる．ネットワークから受信したデータを
           そのまま渡すと 1行が 2回の受信に分かれることがあるので，ヘッダの終わり（空行）まで受信してから
           get_protocol_header_list() に渡すこと（recv_http_header() はそのようにしている）．

@par 変数
@b in_contents  コンテンツ内を処理中であることを表す．@n
@b crlfCount    処理中の CR,LFの数
*/
tList*  get_protocol_header_list_seq(tList* lp, Buffer buf, char deli, int fstline, int rcntnt)
{
    static JBXL_THREAD_LOCAL int crlfCount  = 0;     // 状態はスレッドごとに持つ
    static JBXL_THREAD_LOCAL int inContents = FALSE;
    int i=0, n=0, size;
    tList* node;
    Buffer key, data;

    if (buf.buf==NULL || buf.vldsz<0) return lp;

    if (lp==NULL) {
        crlfCount  = 0;
        inContents = FALSE;
    }

    size = buf.vldsz;
    data = make_Buffer(size+1);
    key  = make_Buffer(LBUF);
    if (data.buf==NULL || key.buf==NULL) goto finish;

    // FIRST LINE 
    if (fstline && lp==NULL) {
        while(i<size && n<size && buf.buf[i]!=0x0a && buf.buf[i]!='\0') {
            data.buf[n++] = buf.buf[i++];
        }
        if (n>0 && data.buf[n-1]==0x0d) {
            i--;
            n--;
        }

        data.buf[n] = '\0';
        data.vldsz  = n;
        if (copy_s2Buffer(HDLIST_FIRST_LINE_KEY, &key)<0) goto finish;
        lp = add_tList_node_Buffer(NULL, key, data);
        if (lp==NULL) goto finish;

        if (i>=size || buf.buf[i]=='\0') goto finish;
        clear_Buffer(&key);
        clear_Buffer(&data);
    }

    // HEADER
    while(i<size && buf.buf[i]!='\0' && !inContents) {
        // Check Previous Line's CR & LF
        if (i+1<size && buf.buf[i]==0x0d && buf.buf[i+1]==0x0a) {
            i = i + 2;
            if (crlfCount==1) {         // for previous called function
                if (copy_s2Buffer(HDLIST_END_KEY, &key)<0) goto finish;
                node = add_tList_node_Buffer(lp, key, data);
                if (node==NULL) goto finish;
                lp = node;
                crlfCount  = 0;
                inContents = TRUE;
                break;  
            }
            else crlfCount = 1;
        }
        else if (buf.buf[i]==0x0a) {
            i = i + 1;
            if (crlfCount==1) {         // for previous called function
                if (copy_s2Buffer(HDLIST_END_KEY, &key)<0) goto finish;
                node = add_tList_node_Buffer(lp, key, data);
                if (node==NULL) goto finish;
                lp = node;
                crlfCount  = 0;
                inContents = TRUE;
                break;  
            }
            else crlfCount = 1;
        }

        // 
        if (i+1<size && buf.buf[i]==0x0d && buf.buf[i+1]==0x0a) {
            i = i + 2;
            if (crlfCount==1) {
                if (copy_s2Buffer(HDLIST_END_KEY, &key)<0) goto finish;
                node = add_tList_node_Buffer(lp, key, data);
                if (node==NULL) goto finish;
                lp = node;
                crlfCount  = 0;
                inContents = TRUE;
                break;  
            }
        }
        else if (i<size && buf.buf[i]==0x0a) {
            i = i + 1;
            if (crlfCount==1) {
                if (copy_s2Buffer(HDLIST_END_KEY, &key)<0) goto finish;
                node = add_tList_node_Buffer(lp, key, data);
                if (node==NULL) goto finish;
                lp = node;
                crlfCount  = 0;
                inContents = TRUE;
                break;  
            }
        }

        if (i>=size || buf.buf[i]=='\0') break;

        // HEADER KEY
        n = 0;
        if (buf.buf[i]==CHAR_TAB || buf.buf[i]==' ') {
            if (copy_s2Buffer(HDLIST_CONTINUE, &key)<0) goto finish;
        }
        else {
            while(i<size && n<LBUF && buf.buf[i]!=deli && buf.buf[i]!='\0') {
                key.buf[n++] = buf.buf[i++];
            }
            key.buf[n] = '\0';
            key.vldsz  = n;
        }
        while (i<size && (buf.buf[i]==deli || buf.buf[i]==' ' || buf.buf[i]==CHAR_TAB)) i++;

        // HEADER VALUE
        n = 0;
        while(i<size && n<size && buf.buf[i]!=0x0a && buf.buf[i]!='\0') {
            data.buf[n++] = buf.buf[i++];
        }
        if (n>0 && data.buf[n-1]==0x0d) {
            i--;
            n--;
        }
        data.buf[n] = '\0';
        data.vldsz  = n;

        node = add_tList_node_Buffer(lp, key, data);
        if (node==NULL) goto finish;
        lp = node;

        crlfCount = 0;
        clear_Buffer(&key);
        clear_Buffer(&data);
    }

    // CONTENTS (Text or Binary)
    if (rcntnt && i<size && inContents) {
        crlfCount = 0;
        clear_Buffer(&key);
        clear_Buffer(&data);
        if (copy_s2Buffer(HDLIST_CONTENTS_KEY, &key)<0) goto finish;

        n = 0;
        while(i<size && n<size) {
            data.buf[n++] = buf.buf[i++];
        }
        data.vldsz = n;

        node = add_tList_node_Buffer(lp, key, data);
        if (node!=NULL) lp = node;
    }
    
finish:
    free_Buffer(&key);
    free_Buffer(&data);

    return lp;
}


/**
tList*  get_protocol_header_list_file(char* fname, char deli, int fstline, int rcntnt)

ファイル fname からヘッダ情報を読み込んで分解し，リストに格納して返す．

@param  fname    読み込むファイル名
@param  deli     ヘッダの見出し(Key)との境界文字．HTTPや SMTPでは ':'
@param  fstline  一行目を特別扱いにするか？ 一行目が key'境界文字' data の形式でないプロトコル用, ex) HTTP, SIP
@param  rcntnt   コンテンツも読むか？

@return ヘッダ情報を格納したリストへのポインタ．ファイルを読めない場合は NULL
*/
tList*  get_protocol_header_list_file(char* fname, char deli, int fstline, int rcntnt)
{
    Buffer buf;
    tList* lp;

    if (fname==NULL) return NULL;

    buf = read_Buffer_file(fname);
    if (buf.buf==NULL) return NULL;
    lp  = get_protocol_header_list(buf, deli, fstline, rcntnt);
    free_Buffer(&buf);

    return lp;
}



//////////////////////////////////////////////////////////////////////////////////////////////////
// Search

/**
Buffer  search_protocol_header(tList* list, char* key, int no) 

ヘッダリストの中から no番目の keyノードを探し出し，値（ldat.val.buf）のコピーを返す．
値が複数行に渡る場合は，@\r@\n を挿入して行を結合する．
検索では keyの長さに合わせる．また, keyはケースインセンシティブ．

@param  list  検索対象のヘッダ方向を格納したリスト
@param  key   ヘッダ種別．
@param  no    同じヘッダ種別のノードが複数ある場合，何番目のノードかを指定する．1から数える．

@return ldat.val.buf のコピー．
*/
Buffer  search_protocol_header(tList* list, char* key, int no) 
{
    tList* pp;
    Buffer buf;

    buf = init_Buffer();
    if (list==NULL || key==NULL) return buf;
    
    pp = strncasecmp_tList(list, key, 0, no);       // 完全一致
    if (pp!=NULL) {
        buf = dup_Buffer(pp->ldat.val);

        while (is_header_continue(pp)) {
            cat_s2Buffer("\r\n", &buf);
            pp = pp->next;
            cat_Buffer(&(pp->ldat.val), &buf);
        }
    }
    
    return buf;
}


/**
Buffer  search_protocol_header_item(tList* list, char* key, int no, char deli, int nm) 

key をキーにした no番目のノードの値の中で，deliを区切りにした nm番目の項目（文字列）を返す．

@param  list  検索対象のヘッダ方向を格納したリスト
@param  key   ヘッダ種別．
@param  no    同じヘッダ種別が複数ある場合，何番目のノードかを指定する．1から数える．
@param  deli  ノード値（文字列）の区切り文字．
@param  nm    deli を区切り文字として何番目の項目か？ 1から数える．

@return 指定した項目（文字列）のコピー．
*/
Buffer  search_protocol_header_item(tList* list, char* key, int no, char deli, int nm) 
{
    Buffer buf, itm;

    buf = search_protocol_header(list, key, no);
    if (buf.buf==NULL) return buf;
    
    itm = cawk_Buffer(buf, deli, nm);
    free_Buffer(&buf);

    return itm;
}


/**
Buffer  search_protocol_header_value(tList* list, char* key, char* data, int no) 

ヘッダリストの中から no番目の keyノードを探し出し，dataで始まるノードの値（ldat.val.buf）のコピーを返す．

key, dataはケースインセンシティブ．data が複数行に継続している場合は，継続している行も単独の行として検査される．

@param  list  検索対象のヘッダ方向を格納したリスト
@param  key   ヘッダ種別．
@param  data  検索するヘッダ値の最初の文字．NULL なら全てと一致．
@param  no    同じヘッダ種別のノードが複数ある場合，何番目のノードかを指定する．1から数える．

@return 一致したノードのノード値のコピー．
*/
Buffer  search_protocol_header_value(tList* list, char* key, char* data, int no) 
{
    Buffer buf;
    char*  str;
    int    len, nm;

    buf = init_Buffer();
    if (list==NULL || key==NULL) return buf;

    if (data==NULL) {
        buf = search_protocol_header(list, key, no);
        return buf;
    }

    buf = init_Buffer();
    len = (int)strlen(data); 
    
    nm = 0;
    while (list!=NULL) {
        if (list->ldat.key.buf!=NULL && !strcasecmp((char*)list->ldat.key.buf, key)) {
            str = (char*)list->ldat.val.buf;

            if (str!=NULL && !strncasecmp(str, data, len)) {
                nm++;
                if (no==nm) {
                    buf = make_Buffer_bystr(str);
                    return buf;
                }
            }

            while (is_header_continue(list)) {
                list = list->next;
                str  = (char*)list->ldat.val.buf;
                if (str!=NULL && !strncasecmp(str, data, len)) {
                    nm++;
                    if (no==nm) {
                        buf = make_Buffer_bystr(str);
                        return buf;
                    }
                }
            }
        }

        list = list->next;
    }

    return buf;
}


/**
Buffer  search_protocol_header_partvalue(tList* list, char* key, char* data, int no) 

ヘッダリストの中から no番目の keyノードを探し出し，dataの文字列を含むノードの値（ldat.val.buf）のコピーを返す．

key, dataはケースインセンシティブ．data が複数行に継続している場合は，継続している行も単独の行として検査される．

@param  list  検索対象のヘッダ方向を格納したリスト
@param  key   ヘッダ種別．
@param  data  検索するヘッダ値の最初の文字．NULL なら全てと一致．
@param  no    同じヘッダ種別のノードが複数ある場合，何番目のノードかを指定する．1から数える．

@return 一致したノードのノード値のコピー．
*/
Buffer  search_protocol_header_partvalue(tList* list, char* key, char* data, int no) 
{
    Buffer buf;
    char*  str;
    int    nm;

    buf = init_Buffer();
    if (list==NULL || key==NULL) return buf;

    if (data==NULL) {
        buf = search_protocol_header(list, key, no);
        return buf;
    }

    buf = init_Buffer();
    //len = (int)strlen(data); 
    
    nm = 0;
    while (list!=NULL) {
        if (list->ldat.key.buf!=NULL && !strcasecmp((char*)list->ldat.key.buf, key)) {
            str = (char*)list->ldat.val.buf;

            if (str!=NULL && strstrcase(str, data)) {
                nm++;
                if (no==nm) {
                    buf = make_Buffer_bystr(str);
                    return buf;
                }
            }

            while (is_header_continue(list)) {
                list = list->next;
                str  = (char*)list->ldat.val.buf;
                if (str!=NULL && strstrcase(str, data)) {
                    nm++;
                    if (no==nm) {
                        buf = make_Buffer_bystr(str);
                        return buf;
                    }
                }
            }
        }

        list = list->next;
    }

    return buf;
}



//////////////////////////////////////////////////////////////////////////////////////////////////
// Set

/**
int  set_protocol_header(tList* list, char* key, char* value, int no, int add_mode)

リスト(lt)中の no番目の keyのノード値に valueを設定する．

no が 0以下の場合は，全ての keyノードの値に対して設定が行われる．
keyノードが存在せず，かつ add_mode==ON の場合は，リストの最後（コンテンツの前）に追加される．

set_value_tList() との違いは，追加時の追加の仕方のみ．(in Lib/tlist.c)

@param  list     処理対象のリスト
@param  key      設定を行うノードのキー部
@param  value    設定される文字列．
@param  no       何個目のノードに対して設定を行うか．1から数える．
                 0以下の場合はkeyが一致するすべてのノードに対して設定を行う．
@param  add_mode この値がON かつ指定したノードが無い場合，ノードリストの最後（ただしコンテンツの前）に追加する．

@retval 0以上    設定されたノードの数．指定されたノードが存在しない場合は（追加された場合も）0
@retval 負数     エラー．追加に失敗した場合は JBXL_MALLOC_ERROR

ヘッダの終わり（HDLIST_END_KEY ノード）が無い場合は，コンテンツ（HDLIST_CONTENTS_KEY ノード）の前，
それも無い場合はリストの最後に追加する（find_protocol_end() を参照）．
*/
int  set_protocol_header(tList* list, char* key, char* value, int no, int add_mode)
{
    int cn = set_value_tList(list, key, no, value, OFF);

    // Not Found
    if (add_mode==ON && cn==0) {
        tList* pm = find_protocol_end(list);
        if (pm==NULL) pm = list;
        if (pm!=NULL && add_tList_node_str(pm, key, value)==NULL) return JBXL_MALLOC_ERROR;
    }

    return cn;
}


/**
int  search_crlfcrlf(char* mesg) 

文字列中の空行を探す．改行コードは 0x0d, 0x0a または 0x0a

@param  mesg  検索する文字列．NULL の場合は JBXL_ARGS_ERROR を返す
@return 空行後の次の行の先頭の位置．0 の場合は空行無し．
*/
int  search_crlfcrlf(char* mesg) 
{
    int cr = 0;     // dummy
    int lf = 0;
    int i;

    if (mesg==NULL)    return JBXL_ARGS_ERROR;
    if (mesg[0]==0x0a) return 1;
    if (mesg[0]==0x0d && mesg[1]==0x0a) return 2;

    i = 0;
    while(mesg[i]!='\0') {
        if      (mesg[i]==0x0d) cr++;   // not used
        else if (mesg[i]==0x0a) lf++;
        else {
            cr = lf = 0;
        }

        if (lf==2) return i+1;
        i++;
    }
    return 0;
}


/**
int  is_header_continue(tList* pp)

pp が指しているヘッダ値が次のリストへ続いているかどうか判定する．
プロトコル上では，ヘッダ値が複数行に渡る場合に相当する．

@param  pp  調べるノード
@retval TRUE   次のノードへ続いている
@retval FALSE  続いていない，または pp が NULL
*/
int  is_header_continue(tList* pp)
{
    if (pp==NULL || pp->next==NULL || pp->next->ldat.key.buf==NULL) return FALSE;
    if (!strcmp((const char*)pp->next->ldat.key.buf, HDLIST_CONTINUE)) return TRUE;
    return FALSE;
}


/**
int  print_protocol_header(tList* pp)

pp のヘッダ部分（以外）を stderr に出力する．

@param  pp       プロトコルヘッダのリスト
@param  content  ON: コンテンツも表示する
*/
void  print_protocol_header(tList* pp, int content)
{
    if (pp==NULL) return;

    if (pp->ldat.id==TLIST_ANCHOR_NODE) pp = pp->next;
    while (pp!=NULL) { /*&& !ex_strcmp(HDLIST_END_KEY,      (char*)pp->ldat.key.buf) */
                    //&& !ex_strcmp(HDLIST_CONTENTS_KEY, (char*)pp->ldat.key.buf)) {
        if (content==ON || !ex_strcmp(HDLIST_CONTENTS_KEY, (char*)pp->ldat.key.buf)) {
            PRINT_MESG("[%s] [%s]\n", (char*)pp->ldat.key.buf, (char*)pp->ldat.val.buf);
        }
        pp = pp->next;
    }
    return;
}


/**
HDLIST_END_KEY のひとつ前のリストへのリンクを返す．
HDLIST_END_KEY が無ければ HDLIST_CONTENTS_KEY のひとつ前，HDLIST_CONTENTS_KEY もなければ最後のリストへのリンクを返す．

@param  lp  プロトコルヘッダのリスト
@return ヘッダ部の最後のノード
*/
tList*  find_protocol_end(tList* lp)
{
    tList* end = search_key_tList(lp, HDLIST_END_KEY, 1);
    if (end==NULL) end = search_key_tList(lp, HDLIST_CONTENTS_KEY, 1);
    //
    if (end!=NULL) end = end->prev;
    else           end = find_tList_end(lp);

    return end;
}


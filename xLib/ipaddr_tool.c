/**  
@brief   IP アドレスやドメイン名のアクセス許可リストの読み込みと，接続元との照合
@file
@author  Fumi Iseki 
@date    2005/09/21

ファイルから IPv4 のアドレスを読み込んで [IPアドレス]/[ネットマスク] の形式に直し，接続元が同じネットワークまたはドメインに含まれるかを調べる．
*/

#include "ipaddr_tool.h"

/**
tList*  read_ipaddr_file(char* fn)

ファイルから IPアドレスを読み込んで，[IPアドレス]/[ネットマスク]　の形式に
変換して，リストに格納する．FQDNはIPアドレスに変換される．@n
FQDNでないドメイン名，文字列は / 以後を無視して文字列のままリストに格納する．

データの読み取り時に次の処理が行なわれる．
<ul>
<li>前後の空白,CR,LFは削除される</li>
<li>空行は無視される．</li>
<li># 以降は無視される．</li>
</ul>

@param  fn  ファイル名
@return リストへのポインタ
*/
tList*  read_ipaddr_file(char* fn)
{
    tList* lp;
    tList* lt;

    lp = read_tList_file(fn, 2);
    if (lp==NULL) return NULL;

    lt = to_ipaddress_list(lp);
    del_all_tList(&lp);

    return lt;
}


/**
tList*  read_ipaddr_fp(FILE* fp)

ファイルから IPアドレスを読み込んで，[IPアドレス]/[ネットマスク]　の形式に
変換して，リストに格納する．FQDNはIPアドレスに変換される．@n
FQDNでないドメイン名，文字列は / 以後を無視して文字列のままリストに格納する．

データの読み取り時に次の処理が行なわれる．
<ul>
<li>前後の空白,CR,LFは削除される</li>
<li>空行は無視される．</li>
<li># で始まる，または 空白(複数)# で始まる行は無視される．</li>
</ul>

@param  fp  ファイルポインタ
@return リストへのポインタ
*/
tList*  read_ipaddr_fp(FILE* fp)
{
    tList* lp;
    tList* lt;

    lp = read_tList_fp(fp, 1);
    if (lp==NULL) return NULL;

    lt = to_ipaddress_list(lp);
    del_all_tList(&lp);

    return lt;
}


/**
ネットマスクが書かれていて，その形式が正しくない場合に TRUE を返す．空白，',' 以降はコメントとみなす．
メモリ不足で調べられない場合も TRUE を返す．
*/
static int  _is_invalid_netmask(const char* str)
{
    unsigned char* num;
    char*  buf;
    size_t n = strcspn(str, "/, ");
    size_t len;

    if (str[n]!='/' || str[n+1]=='\0') return FALSE;            // ネットマスクは省略されている

    // アドレス部を正しいものに置き換えて，ネットマスク部だけを調べる
    len = strlen(str+n);
    buf = (char*)malloc(len+8);
    if (buf==NULL) return TRUE;
    memcpy(buf, "0.0.0.0", 7);
    memcpy(buf+7, str+n, len+1);

    num = to_address_num8_ipv4(buf, 0);
    free(buf);
    if (num==NULL) return TRUE;
    free(num);
    return FALSE;
}


/**
tList*  to_ipaddress_list(tList* lp)

リスト中の IPアドレスを [IPアドレス]/[ネットマスク]　の形式に
変換して，新しいリストに格納する．FQDNはIPアドレスに変換される．@n
変換に to_address_num8() を使用．CIDER対応．

FQDNでないドメイン名，文字列は / 以後を無視して文字列のまま 新しいリストに格納する．
後の is_host_in_list()などを高速に行なうための前処理．

ネットマスクが書かれているが，その形式が正しくない場合（例：10.0.0.0/33）は，ネットマスクが省略されたとはみなさず，
元の文字列のまま格納し，stderr にメッセージを出力する．この要素は，どのホストにも一致しない．@n
戻り値を NULL にしないのは，NULL（リスト無し）を「制限無し」とみなすプログラムがあるためである．@n
@attention 拒否リストの場合は，正しくない行のホストは拒否されない．

@param  lp  変換前（ファイルなどから読み込んだまま）のデータの入ったリスト
@return 変換して新しく生成したリスト．メモリ不足の場合は NULL（途中まで作ったリストは解放する）．
*/
tList*  to_ipaddress_list(tList* lp)
{
    unsigned char* num;
    char*          addr;
    tList* ls = NULL;
    tList* lt = NULL;

    if (lp==NULL) return NULL;
    if (lp->ldat.key.buf==NULL) return NULL;

    while (lp!=NULL) {
        if (lp->ldat.key.buf!=NULL && strlen((const char*)lp->ldat.key.buf)>0) {
            if ((lp->ldat.key.buf)[0]!='#') {
                num = to_address_num8_ipv4((char*)lp->ldat.key.buf, 1);
                if (num!=NULL) {
                    addr = to_address_char8_ipv4(num);
                    free(num);
                    if (addr==NULL) {           // ここで addr==NULL となる場合はメモリ不足のみ
                        del_tList(&lt);
                        return NULL;
                    }
                    ls = add_tList_node_str(ls, addr, NULL);
                    free(addr);
                    if (ls==NULL) {
                        del_tList(&lt);
                        return NULL;
                    }
                }
                else if (_is_invalid_netmask((const char*)lp->ldat.key.buf)) {
                    print_message("to_ipaddress_list: ERROR: invalid netmask [%s]\n", (char*)lp->ldat.key.buf);
                    ls = add_tList_node_str(ls, lp->ldat.key.buf, NULL);
                    if (ls==NULL) {
                        del_tList(&lt);
                        return NULL;
                    }
                }
                else {
                    addr = awk((char*)lp->ldat.key.buf, '/', 1);
                    if (addr!=NULL) {
                        int i = 0;
                        while(addr[i]!='\0' && addr[i]!=',' && addr[i]!=' ') i++;
                        addr[i] = '\0';
                        ls = add_tList_node_str(ls, addr, NULL);
                        free(addr);
                        if (ls==NULL) {
                            del_tList(&lt);
                            return NULL;
                        }
                    }
                }
                if (lt==NULL) lt = ls;
            }
        }
        lp = lp->next;
    }
    
    return lt;
}


/**
ホスト名 hname がドメイン dom（または dom そのもの）に含まれるか．ラベル単位で比較する．
*/
static int  _is_host_in_domain(const char* dom, const char* hname)
{
    size_t dl = strlen(dom);
    size_t hl = strlen(hname);

    if (dl==0 || hl<dl) return FALSE;
    if (strncasecmp(dom, hname+hl-dl, dl)) return FALSE;
    if (hl==dl || dom[0]=='.' || hname[hl-dl-1]=='.') return TRUE;
    return FALSE;
}


/**
int  is_host_in_list(tList* lp, unsigned char* num, char* hname)

リストlpの キー部に格納されている ホスト情報と num, hname が同じネットワークに属するか
どうかをチェックする．num と hname はどちらか一方が指定されていれば十分である．

先ず，lpのキー部（FQDN）と hname が比較される．つまり，キー部がドメイン名の一部の場合は 
hnameと比較する（ラベル単位の後方一致．大文字小文字は区別しない）．@n
キー部が example.com の場合，example.com と www.example.com は一致するが，badexample.com は一致しない
（以前は文字単位の後方一致だったので一致していた）．キー部を .example.com と書いた場合は，サブドメイン（www.example.com など）だけに一致する．@n
次に，lpのキー部がドメイン名でない場合（IPアドレスの場合）は num と比較される．
    
@param  lp     チェックするIPアドレス（文字列）の格納されているリスト．
@param  num    比較するIPアドレス（1byte unsigned 整数型）4Byte．
               8Byte型(addr/mask)でも作動するが，ネットマスク部はされる．
@param  hname  比較するホスト名（文字列）．通常は numから逆引きされたもの．

@retval TRUE   リスト中に同じネットワークに属するエントリが存在する．
@retval FALSE  リスト中に同じネットワークに属するエントリは存在しない．
*/
int  is_host_in_list(tList* lp, unsigned char* num, char* hname)
{
    unsigned char* addr;

    if (lp==NULL) return FALSE;
    if (lp->ldat.key.buf==NULL) return FALSE;
    if (hname==NULL && num==NULL) return FALSE;

    while (lp!=NULL) {
        if (lp->ldat.key.buf!=NULL && strlen((const char*)lp->ldat.key.buf)>0) {
            addr = to_address_num8_ipv4((char*)lp->ldat.key.buf, 0);
            if (addr==NULL && hname!=NULL) {
                // '/' を含むものはホスト名ではない（ネットマスクが正しくない等）
                if (strchr((const char*)lp->ldat.key.buf, '/')==NULL && _is_host_in_domain((const char*)lp->ldat.key.buf, hname)) return TRUE;
            }
            else if(addr!=NULL && num!=NULL) {
                int same = is_same_network_num_ipv4(addr, num, &(addr[4]));
                free(addr);
                if (same) return TRUE;
            }
            else if (addr!=NULL) free(addr);
        }
        lp = lp->next;
    }
    
    return FALSE;
}


/**
int  is_ipaddr_num_in_list(tList* lp, unsigned char* num)

リストlpの キー部に格納されている ホスト情報と num が同じネットワークに属するかどうかをチェックする．@n
リストのキー部がFQDNであってもチェック可能．

@param  lp    チェックするIPアドレス（文字列）の格納されているリスト．
@param  num   比較するIPアドレス（バイナリ）4Byte．
              8Byte型(addr/mask)でも作動するが，ネットマスク部は無視される．

@retval TRUE  リスト中に同じネットワークに属するエントリが存在する．
@retval FALSE リスト中に同じネットワークに属するエントリは存在しない．
*/
int  is_ipaddr_num_in_list(tList* lp, unsigned char* num)
{
    unsigned char* addr;

    if (lp==NULL || num==NULL) return FALSE;
    if (lp->ldat.key.buf==NULL) return FALSE;

    while (lp!=NULL) {
        if (lp->ldat.key.buf!=NULL && strlen((const char*)lp->ldat.key.buf)>0) {
            addr = to_address_num8_ipv4((char*)lp->ldat.key.buf, 1);
            if (addr!=NULL) {
                int same = is_same_network_num_ipv4(num, addr, &(addr[4]));
                free(addr);
                if (same) return TRUE;
            }
        }
        lp = lp->next;
    }
    
    return FALSE;
}


/**
void  print_address_in_list(FILE* fp, tList* lp)

リスト中のドメイン名，またはIPアドレスを表示する．
FQDNはIPアドレスに変換して表示する．

@param  fp  出力先のファイル記述子
@param  lp  ドメイン名またはIPアドレスをキー部に格納したリストへのポインタ
*/
void  print_address_in_list(FILE* fp, tList* lp)
{
    unsigned char* addr;

    if (fp==NULL) fp = stderr;

    while (lp!=NULL) {
        if (lp->ldat.key.buf!=NULL && strlen((const char*)lp->ldat.key.buf)>0) {
            addr = to_address_num8_ipv4((char*)lp->ldat.key.buf, 1);
            if (addr!=NULL) {   
                fprintf(fp, "[%d.%d.%d.%d/%d.%d.%d.%d]\n", addr[0],addr[1],addr[2],addr[3],addr[4],addr[5],addr[6],addr[7]);
                free(addr);
            }
            else {      // 恐らくドメイン名
                fprintf(fp, "[%s]\n", lp->ldat.key.buf);
            }
        }
        lp = lp->next;
    }
    return;
}



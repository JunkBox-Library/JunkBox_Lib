/**
@brief   ASN.1 の DER 形式のデータの生成と，tDER のツリーへの解析，表示
@file
@author  Fumi.Iseki (C)

整数の DER 表現との変換，ノードの長さの取得，ノードの読み飛ばしも行う．公開鍵 (SPKI) の処理などで使用する．
*/

#include <limits.h>

#include "asn1_tool.h"


///////////////////////////////////////////////////////////////////////////////////////////////////////////
// ASN.1/DER
//

static int der_size(const unsigned char* buf, int available, int* value_size)
{
    if (buf==NULL || available<2 || (buf[0]&31)==31) return 0;
    int size = buf[1];
    int header = 2;
    if (size>=128) {
        int count = size-128;
        if (count==0 || count>(int)sizeof(int) || count>available-header) return 0;
        size = 0;
        while (count-- > 0) {
            if (size>(INT_MAX-buf[header])/256) return 0;
            size = size*256+buf[header++];
        }
    }
    if (size>available-header) return 0;
    if (value_size!=NULL) *value_size = size;
    return header+size;
}


/**
int  skip_DER_node(Buffer param, unsigned char node, int ls, int* lp) 

ノードオブジェクト paramの中の ls の位置から[ノード(node)]と[ノード値の長さ]を
スキップして，[ノード値]の位置(return値)とそのノード値の長さ *lp を返す．

@param      param  ノードオブジェクト全体
@param      node   現在のノード（確認のために指定）
@param      ls     ノードオブジェクト全体内での操作開始点  
@param[out] lp     関数終了時に，そのノードのノード値の長さが格納される．値は指定しない．

@return            そのノードのノード値の先頭位置．

@code
参考：                          ↓ls
    [ノードオブジェクト] = .....[ノード(node)][ノード値の長さ(*lp)][ノード値][ノード].......
                                                                      ↑return
    [ノード値]として，その中に[ノードオブジェクト]を含む場合もある（階層構造を取り得る）
@endcode
*/
int  skip_DER_node(Buffer param, unsigned char node, int ls, int* lp) 
{
    if (param.buf==NULL || lp==NULL || ls<0 || ls>=param.vldsz || param.buf[ls]!=node) return -1;
    int count = der_size(param.buf+ls, param.vldsz-ls, lp);
    return count==0 ? -1 : ls+count-*lp;
}


/**
Buffer  node2DER(Buffer pt, unsigned char node)

データを DER形式に変換する．
現在は JBXL_ASN1_INT, JBXL_ASN1_SEQ, JBXL_ASN1_BIT のみをサポート．

@param  pt    変換するデータ. JBXL_ASN1_BIT は 8bit区切りのみ対応．
@param  node  データ形式のノード．JBXL_ASN1_INT, JBXL_ASN1_SEQ, JBXL_ASN1_BIT をサポート．デフォルト動作は JBXL_ASN1_SEQ

@return DER形式へ変換されたデータ．
*/
Buffer  node2DER(Buffer pt, unsigned char node)
{
    int  sz, len, pp;
    unsigned char cnt;
    Buffer    buf;

    len = get_size_toDER(pt, node);  
    if (len<=0) return init_Buffer();
    buf = make_Buffer(len);
    if (buf.buf==NULL) return buf;
    sz = pt.vldsz;
    pp = len - sz;                  // ノード値の格納場所の先頭
    memcpy(buf.buf+pp, pt.buf, sz);

    pp--;
    if (node==JBXL_ASN1_INT) {
/*
        int2bin_DER() で処理済み
        if (pt.buf[0]>=0x80) {
            sz++;
            buf.buf[pp--] = 0x00;
        }
*/
    }
    else if (node==JBXL_ASN1_BIT) {
        sz++;
        buf.buf[pp--] = 0x00;
    }

    buf.buf[0] = node;

    cnt = 0;
    if (sz>=128) {
        cnt++;
        while (sz>=256) {
            buf.buf[pp--] = sz % 256;
            sz >>= 8;
            cnt++;
        }
        buf.buf[pp] = (unsigned char)sz;
        buf.buf[1]  = 0x80 + cnt;
    }
    else {
        buf.buf[1] = (unsigned char)sz;
    }

    buf.vldsz = len;
    return buf;
}


/**
Buffer  int2bin_DER(long int n)

整数を DER形式のバイナリに変換する．ただし,INTノードは付けない．

@param  n  変換する整数値
@return DERのバナリ形式．

@note
扱える値は long int 型の範囲だけである（Windows では 32bit）．鍵などの大きな整数は，OpenSSL の関数などで DER に変換する．
*/
Buffer  int2bin_DER(long int n)
{
    unsigned long bits = (unsigned long)n;
    unsigned char data[sizeof(bits)];
    for (size_t i=sizeof(data); i>0; i--) {
        data[i-1] = (unsigned char)bits;
        bits >>= 8;
    }
    size_t first = 0;
    while (first+1<sizeof(data) &&
           ((data[first]==0 && data[first+1]<128) ||
            (data[first]==255 && data[first+1]>=128))) first++;
    return set_Buffer(data+first, (int)(sizeof(data)-first));
}


/**
long int  bin2int_DER(Buffer buf)

DER の INTEGER の値部（ビッグエンディアン，2の補数）を整数に変換する．

@param  buf  値部のデータ
@return 変換した値．データが無い場合と，long int に収まらない長さの場合は 0（値の 0 と区別できない）．
*/
long int  bin2int_DER(Buffer buf)
{
    if (buf.buf==NULL || buf.vldsz<=0 || buf.vldsz>(int)sizeof(long)) return 0;
    int negative = (buf.buf[0]&128)!=0;
    long value = 0;
    for (int i=0; i<buf.vldsz; i++) {
        int byte = negative ? 255-buf.buf[i] : buf.buf[i];
        value = value*256+byte;
    }
    return negative ? -value-1 : value;
}


/**
int  get_size_toDER(Buffer pt, unsigned char node)

データをDER形式に変換した場合の長さを計算する．
整数 JBXL_ASN1_INT の場合は，先に int2bin_DER() でバイナリ化しておかなければならない．
 
@param  pt    計算対象のデータ．
@param  node  データ形式のノード．JBXL_ASN1_INT, JBXL_ASN1_SEQ, JBXL_ASN1_BIT をサポート．デフォルト動作は JBXL_ASN1_SEQ

@return データをDER形式に変換した場合の長さ．エラーの場合は 0．
*/
int  get_size_toDER(Buffer pt, unsigned char node)
{
    int  sz, div, cnt;

    sz = pt.vldsz;
    if (sz<0 || sz>INT_MAX-8 || (sz>0 && pt.buf==NULL)) return 0;
    if (node==JBXL_ASN1_BIT) sz++;    // 未使用bit数を格納する先頭データ用

    cnt = 1;                    // ノード長のバイト数
    div = sz;
    if (div>=128) cnt++;        // ノード長のバイト数が2以上の場合
    while (div>=256) {
        div >>= 8;
        cnt++;
    }
    sz = sz + cnt + 1;          // 1=>node
    return sz;
}



//////////////////////////////////////////////////////////////////////////////////////
//
//

/// buf の中の DER の要素を順に読み，parent の子ノードにする（構造型は再帰する）．depth は入れ子の深さで，128 を超えるとエラー．
/// 成功すれば TRUE．形式の間違い，メモリ不足は FALSE（途中までの子ノードは parent に残る）．
static int der_parse_children(tDER* parent, const Buffer* buf, int depth)
{
    if (depth>128 || buf->vldsz<0 || buf->buf==NULL) return FALSE;

    for (int pos=0; pos<buf->vldsz;) {
        int value_size;
        int size = der_size(buf->buf+pos, buf->vldsz-pos, &value_size);
        if (size==0) return FALSE;
        tDER* node = new_DER_node();
        if (node==NULL) return FALSE;

        node->ldat.id = buf->buf[pos];
        node->ldat.lv = size;
        node->ldat.val = set_Buffer(buf->buf+pos+size-value_size, value_size);
        if (node->ldat.val.buf==NULL) {
            del_DER(&node);
            return FALSE;
        }
        add_DER_node(parent, node);
        if (node->ldat.id & JBXL_ASN1_CNSTRCTD) {
            if (!der_parse_children(node, &node->ldat.val, depth+1)) return FALSE;
            free_Buffer(&node->ldat.val);
        }
        pos += size;
    }
    return TRUE;
}


/**
tDER*  DER_parse(tDER* der, Buffer* buf)

DER形式のバイナリをパースして，tDER (tTree) 形式のツリー構造に格納する@n

@param  der      生成したツリー構造を繋げるツリー．NULLなら新規のツリーを作る（トップのノードは JBXL_ASN1_ANCHOR）
@param  buf      解析を行う DER形式のバイナリー

@retval NULL以外 木構造 tDER のトップへのポインタ．
@retval NULL     処理不能．

@attention この関数によって取得した木構造 tDER は必ず del_DER() で消去すること．
*/
tDER*  DER_parse(tDER* der, Buffer* buf)
{
    if (buf==NULL || buf->buf==NULL || buf->vldsz<=0) return NULL;

    tDER* root = new_DER_node();
    if (root==NULL) return NULL;
    root->ldat.id = JBXL_ASN1_ANCHOR;
    root->ldat.lv = buf->vldsz;
    root->state = JBXL_STATE_ANCHOR;
    if (!der_parse_children(root, buf, 0)) {
        del_DER(&root);
        return NULL;
    }
    if (der==NULL) return root;

    tDER* child = root->next;
    root->next = root->yngr = NULL;
    while (child!=NULL) {
        tDER* next = child->ysis;
        add_DER_node(der, child);
        child = next;
    }
    del_DER(&root);
    return der;
}


/// buf の中の DER の要素を der の子ノードにする．buf が NULL なら der 自身の値を使う．失敗した場合は der->state が JBXL_ERROR になる．
void  _DER_parse_children(tDER* der, Buffer* buf)
{
    if (der==NULL) return;
    if (buf==NULL) buf = &der->ldat.val;
    if (!der_parse_children(der, buf, 0)) der->state = JBXL_ERROR;
}


/**
int  set_DER_node(tDER* der, unsigned char* buf)

DER形式のバイナリ buf に格納されている最初のデータを tDER ツリーの最期に格納する．@n

@param   der    格納先の tDER ツリー
@param   buf    格納との tDER形式のバイナリー

@return  bufの格納されたデータの長さ．
*/
int  set_DER_node(tDER* der, unsigned char* buf)
{
    if (der==NULL || buf==NULL) return 0;

    int len = 0;
    int cnt = get_DER_size(buf, &len);

    der->ldat.id  = (int)(*buf);         // buf[0] Tag
    der->ldat.lv  = cnt;
    der->ldat.val = set_Buffer((void*)(buf+cnt-len), len);

    return cnt;
}


/**
int  get_DER_size(unsigned char* buf, int* valsz)

DER形式のバイナリ buf に格納されている最初のデータの，全体の長さとノード値の長さを返す．@n
返された値は計算上の値であり，bufがそれだけのデータを持っていない可能性もある@n

@param[in]   buf      完全な長さフィールドを含む DERバイナリー．外部入力には DER_parse() を使う．
@param[out]  valsz    ノード値のデータの長さを格納する変数．NULLなら計算しない．

@return          データ全体の長さ
@retval val      ノード値のデータの長さ
*/
int  get_DER_size(unsigned char* buf, int* valsz)
{
    return der_size(buf, INT_MAX, valsz);
}


/**
void  print_tDER(FILE* fp, tDER* pp)

tDERツリーの表示．ポインタ pp以降の全てのノードを fp に出力する．

@param  fp     出力するファイルへのポインタ．NULLの場合は stderr
@param  pp     表示を開始するノードへのポインタ．

///////////////////////////////////////////////
最初の行はアンカー

04 05 69 73 65 6b 69
[04] UNIVERSAL PRIMITIVE OCTET_STRING 7, 5 : "iseki" 
  7: 全体長
  5: iseki の長さ

[ID] CLASS PRIMITIVE/CONSTRUCTED TAG/(num) data_size, contents_size : contents
*/
void  print_tDER(FILE* fp, tDER* pp)
{
    if (fp==NULL) fp = stderr;
    if (pp!=NULL && pp->ldat.id==JBXL_ASN1_ANCHOR) pp = pp->next;

    if (pp!=NULL) {
        while(pp->esis!=NULL) pp = pp->esis;
        do {
            int i;
            tList_data ld = pp->ldat;

            for(i=0; i<pp->depth-1; i++) fprintf(fp, "    ");
            if (pp->depth-1>0) fprintf(fp, " -> ");
            fprintf(fp, "%d: ", pp->depth);
            asn1_print_id(fp, ld.id);
            fprintf(fp, "%d, %d ", ld.lv, ld.val.vldsz);
            asn1_print_tag_value(fp, ld.id, ld.val);
            fprintf(fp, "\n");

            if (pp->next!=NULL) print_tDER(fp, pp->next);

            pp = pp->ysis;
        } while(pp!=NULL);
    }
    else {
        fprintf(fp, "(Tree is NULL)\n");
    }
    fflush(fp);

    return;
}


/*
Buffer* DER_inverse_parse(tDER* pp);
{
    Buffer* buf = new_Buffer(0);

    return buf;
}
*/

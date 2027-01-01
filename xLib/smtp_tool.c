/**
@brief   SMTP のコマンドからの宛先とメールアドレスの取り出しと，メール本文の終わり (ピリオドだけの行) の検出
@file    smtp_tool.c
@author  Fumi.Iseki (C)
@date    2005/12/25
*/

#ifdef CPLUSPLUS
    #undef CPLUSPLUS
#endif


#include "smtp_tool.h"
#include "mime_tool.h"


/**
char*  get_smtp_rcpt(char* mesg)

mesg から RCPT TO: コマンドを検索し，配送先のメールアドレスを返す．要 free()
mesg が NULL，RCPT TO: コマンドでない場合，またはメモリ不足の場合は NULL を返す．

@param  mesg  受信したコマンドの行
@return メールアドレス．要 free()．得られない場合は NULL
*/
char*  get_smtp_rcpt(char* mesg)
{
    char* pp;
    char* pt;
    char* pc;
    char* pa = NULL;

    if (mesg==NULL) return NULL;
    pp = awk(mesg, ':', 1);
    pc = pack_char(pp, ' ');
    freeNull(pp);
    if (pc==NULL) return NULL;

    if (!strcasecmp("RCPT TO", pc)) {
        pp = (char*)malloc(strlen((const char*)mesg)+1);
        pt = strstr(mesg, ":");
        if (pp==NULL || pt==NULL) {
            if (pc!=NULL) freeNull(pc);
            if (pp!=NULL) freeNull(pp);
            return NULL;
        }
        memset(pp, 0, strlen((const char*)mesg)+1);
        memcpy(pp, pt, strlen((const char*)pt));

        pa = get_smtp_mailbox(pp);
        freeNull(pp);
    }

    freeNull(pc);
    return pa;
}


/**
char*   get_smtp_mailbox(char* mesg)

@<forward-path> から @<mailbox> を返す．see RFC821 @n
RFC821の @<mailbox> とは，通常のメールアドレスのこと．

後ろの文字から探索し，(':' || '<' || ' ') 〜 !(' ' && '>' && CR && LF) を取り出す．要 free()
mesg が NULL，またはメモリ不足の場合は NULL を返す．

@param  mesg  メールアドレスを含む文字列
@return メールアドレス．要 free()．失敗した場合は NULL
*/
char*   get_smtp_mailbox(char* mesg)
{
    int i, j, k, l;
    char* mb;

    if (mesg==NULL) return NULL;

    i = strlen((const char*)mesg);
    mb = (char*)malloc(i+1);
    if (mb==NULL) return NULL;
    memset(mb, 0, i+1);

    i--;
    while(i>=0) {
        if (mesg[i]!=' ' && mesg[i]!='>' && mesg[i]!=CHAR_CR && mesg[i]!=CHAR_LF) break;    
        i--;
    }
    l = i;

    while(i>=0) {
        if (mesg[i]==':' || mesg[i]=='<' || mesg[i]==' ') break;    
        i--;
    }
    k = i + 1;

    for (i=k, j=0; i<=l; i++) mb[j++] = mesg[i];

    return mb;
}


/**
int   is_smtp_onecommand(char* mesg, char* com)

DATA, RSETなどの空白無し，引数なしのコマンドを識別する．
mesg の最初の単語（行末の CR LF を除く）が com と一致すれば TRUE を返す（大文字小文字は区別しない）．
mesg または com が NULL の場合は FALSE を返す．

@param  mesg  受信したコマンドの行
@param  com   比較するコマンド
@retval TRUE   一致した
@retval FALSE  一致しない
*/
int   is_smtp_onecommand(char* mesg, char* com)
{
    int   ret = FALSE;
    char* pp;
    char* pc;

    if (mesg==NULL || com==NULL) return FALSE;

    pp = pack_char(mesg, ' ');
    pc = awk(pp, ' ', 1);
    freeNull(pp);
    if (pc==NULL) return FALSE;

    size_t len = strlen((const char*)pc);
    while (len>0 && (pc[len-1]==CHAR_CR || pc[len-1]==CHAR_LF)) pc[--len] = '\0';   // 行末の CR LF を除く
    if (!strcasecmp(com, pc)) ret = TRUE;      // 完全一致（以前は前方一致で，DATAX なども DATA と判定していた）

    freeNull(pc);
    return ret;
}
    

/**
int  smtp_check_dot_r(char* mesg, int* state)

メールの終わり "@\r@\n.@\r@\n" を探す（状態を呼び出し側が持つ版）．

受信したデータを順に渡す．終わりの "@\r@\n.@\r@\n" が受信の区切りをまたいでいても検出する．
DATA の直後（行頭）に ".@\r@\n" が来た場合（本文が空のメール）も検出する．

@param  mesg   受信したデータ（NUL 終端の文字列）
@param  state  解析の状態．最初は 0 を入れて渡す．TRUE を返した後は 0 に戻る（次のメールにそのまま使える）．

@retval TRUE   @\r@\n.@\r@\n を見つけた
@retval FALSE  見つからない．または mesg か state が NULL
*/
int  smtp_check_dot_r(char* mesg, int* state)
{
    static const char eom[] = "\r\n.\r\n";
    int   matched;
    char* p = mesg;

    if (mesg==NULL || state==NULL) return FALSE;

    // *state==0 は初期状態（行頭．"\r\n" の直後と同じ）．それ以外は一致した文字数+1
    matched = (*state<=0 || *state>5) ? 2 : *state-1;

    while (*p!='\0') {
        if (*p==eom[matched]) matched++;
        else if (*p=='\r') matched = 1;
        else matched = 0;

        if (matched==5) {
            *state = 0;
            return TRUE;
        }
        p++;
    }
    *state = matched + 1;
    return FALSE;
}


/**
int  smtp_check_dot(char* mesg) 

メールの終わり "@\r@\n.@\r@\n" を探す．smtp_check_dot_r() の状態をスレッドごとの静的変数に持つ版．

以前の版は，終わりが受信の区切りをまたぐと検出できない場合があり（"@\r@\n." と "@\r@\n" に分かれた場合など），
見つける前に止めたセッションの状態が次のセッションに残っていた．
状態は TRUE を返すと初期状態に戻る．同じスレッドで複数のセッションを並行して扱う場合は smtp_check_dot_r() を使うこと．

@return @\r@\n.@\r@\n を見つけたら TRUE, 無かったら FALSE
*/
int  smtp_check_dot(char* mesg) 
{
    static JBXL_THREAD_LOCAL int state = 0;

    return smtp_check_dot_r(mesg, &state);
}


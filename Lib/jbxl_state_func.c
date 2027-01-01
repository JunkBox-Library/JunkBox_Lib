/** 
@brief   状態番号 (エラーコード) と説明文の対応表の登録と，英語・日本語での説明の表示
@file
@author  Fumi.Iseki (C)

番号は jbxl_state.h で定義する．全状態の登録を行う jbxl_state.c は make_state_c で生成される．
*/

#include "tlist.h"
#include "jbxl_state.h"


tList* _jbxl_state_list    = NULL;
tList* _jbxl_state_pointer = NULL;


/**
void  jbxl_fprint_state(FILE* fp, int no)

JBXLライブラリの state の情報を表示する．
デバッグ用．

@param  fp    出力先のファイル識別子
@param  no    JBXLライブラリの state番号
*/
void  jbxl_fprint_state(FILE* fp, int no)
{
    if (fp==NULL) fp = stderr;
    if (_jbxl_state_list==NULL) jbxl_init_state_info();

    tList* lt = search_id_tList(_jbxl_state_list, no, 1);
    if (lt==NULL) {
        fprintf(fp, "JBXL_STATE: %d: Error Message is not exist!\n", no);
    }
    else {
        fprintf(fp, "JBXL_STATE: %s: %d\n", lt->ldat.key.buf, no);
    }
}


/**
void  jbxl_fprint_state_jp(FILE* fp, int no)

JBXLライブラリの state の詳細情報（日本語）を表示する．
デバッグ用．

@param  fp    出力先のファイル識別子
@param  no    JBXLライブラリの state番号
*/
void  jbxl_fprint_state_jp(FILE* fp, int no)
{
    if (fp==NULL) fp = stderr;
    if (_jbxl_state_list==NULL) jbxl_init_state_info();

    tList* lt = search_id_tList(_jbxl_state_list, no, 1);
    if (lt==NULL) {
        fprintf(fp, "JBXL_STATE: %d: Error Message is not exist!\n", no);
    }
    else {
        fprintf(fp, "JBXL_STATE: %s: %d: %s\n", lt->ldat.key.buf, no, lt->ldat.val.buf);
    }
}



//////////////////////////////////////////////////////

/**
void  jbxl_init_state_info(void)

state 番号と名前・説明の対応表を作る．jbxl_fprint_state() などが必要に応じて呼び出すので，通常は直接呼ばなくてよい．
既に表がある場合は作り直す．表はプロセス全体で共有する（排他はしない）．
*/
void  jbxl_init_state_info(void)
{
    if (_jbxl_state_list!=NULL) {
        del_tList(&_jbxl_state_list);
        _jbxl_state_pointer = NULL;
    }

    jbxl_add_state(JBXL_STATE_ANCHOR, "JBXL_STATE_ANCHOR", "アンカー");
    if (_jbxl_state_pointer==NULL) return;
    _jbxl_state_list = _jbxl_state_pointer;
    jbxl_add_all_states();
}


/**
void  jbxl_add_state(int id, const char* smb, const char* str)

state 番号の対応表に 1件追加する．メモリ不足の場合は何も追加しない．

@param  id   state 番号
@param  smb  state の名前（マクロ名）
@param  str  state の説明
*/
void  jbxl_add_state(int id, const char* smb, const char* str)
{
    tList* node = add_tList_node_bystr(_jbxl_state_pointer, id, 0, smb, str, NULL, 0);
    if (node!=NULL) _jbxl_state_pointer = node;
}


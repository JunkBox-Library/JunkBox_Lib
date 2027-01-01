/**
@brief   BVH 形式のモーションデータの解析，生成，表示を行う C 言語用ライブラリ
@file
@author  Fumi.Iseki (C)

HIERARCHY 部をジョイントの木 (tTree) に，MOTION 部をフレームごとの数値の配列に読み込む．
*/

#include <limits.h>
#include <stdint.h>

#include "xtools.h"
#include "bvh_tool.h"


///////////////////////////////////////////////////////////////////////////////////
// Basic Function of BVHData
//

/**
空の BVHData を作る．要 del_BVHData()．メモリ不足の場合は NULL．

@return 作成した BVHData．要 del_BVHData()．メモリ不足の場合は NULL
*/
BVHData*   new_BVHData(void)
{
    BVHData* bvh = NULL;

    bvh = (BVHData*)malloc(sizeof(BVHData));
    if (bvh==NULL) return NULL;
    
    init_BVHData(bvh);

    return bvh;
}


/**
BVHData を中のデータを含めて解放し，*bvh を NULL にする．

@param[in,out] bvh  BVHData へのポインタのアドレス．削除後 *bvh は NULL になる
*/
void  del_BVHData(BVHData** bvh)
{
    if (bvh==NULL || *bvh==NULL) return;

    clear_BVHData(*bvh);
    free(*bvh);

    *bvh = NULL;
    return;
}


/**
BVHData を初期化する．既に持っているデータは解放しない．

@param  bvh  初期化する BVHData．持っている領域は解放しない
*/
void  init_BVHData(BVHData* bvh)
{
    if (bvh==NULL) return;

    memset(bvh, 0, sizeof(BVHData));
    bvh->state = JBXL_NORMAL;

    return;
}


/**
BVHData の中のデータを解放し，初期化する．bvh 自体は解放しない．

@param  bvh  対象の BVHData．NULL なら何もしない．bvh 自体は解放しない
*/
void  clear_BVHData(BVHData* bvh)
{
    if (bvh==NULL) return;

    if (bvh->hierarchy!=NULL) {
        del_tTree(&bvh->hierarchy);
        bvh->hierarchy = NULL;
    }
    if (bvh->motion!=NULL) {
        free(bvh->motion);
        bvh->motion = NULL;
    }
    if (bvh->offset!=NULL) {
        free(bvh->offset);
        bvh->offset = NULL;
    }

    init_BVHData(bvh);

    return;
}



///////////////////////////////////////////////////////////////////////////////////
// Tiny Tools 
//

/**
tList*  bvh_get_seq_data(FILE* fp)

fp の一行分のデータに含まれる項目を空白を区切りにしてリストに格納する．

@param fp   読み出しファイルの識別子
@return     アイテムを格納したリストへのポインタ．失敗した場合は NULL
*/
tList*  bvh_get_seq_data(FILE* fp)
{
    if (fp==NULL) return NULL;

    char chunk[LBUF];
    if (fgets(chunk, sizeof(chunk), fp)==NULL) return NULL;

    Buffer line = make_Buffer_bystr(chunk);
    while (line.buf!=NULL && strchr(chunk, '\n')==NULL && !feof(fp)) {
        if (fgets(chunk, sizeof(chunk), fp)==NULL) break;
        if (cat_s2Buffer(chunk, &line)<0) {
            free_Buffer(&line);
            return NULL;
        }
    }
    char* pack = ferror(fp) ? NULL : pack_char((char*)line.buf, ' ');
    free_Buffer(&line);
    if (pack==NULL) return NULL;
    if (replace_str(pack, 0, " :", ":")==NULL) {
        free(pack);
        return NULL;
    }

    tList* list = NULL;
    tList* tail = NULL;
    char* token = pack;
    int id = 1;
    do {
        char* delimiter = strchr(token, ' ');
        if (delimiter!=NULL) *delimiter = '\0';
        tList* node = add_tList_node_bystr(tail, id++, 0, *token=='\0' ? NULL : token, NULL, NULL, 0);
        if (list==NULL) list = node;
        if (node==NULL || (*token!='\0' && node->ldat.key.buf==NULL)) {
            del_tList(&list);
            break;
        }
        tail = node;
        token = delimiter==NULL ? NULL : delimiter+1;
    } while (token!=NULL);
    free(pack);

    return list;
}


/**
tList*  bvh_find_line(FILE* fp, const char* key)

fp のファイルから keyで始まる行を探し出し，その行に含まれる項目を空白を区切りにしてリストに格納する．

@param fp   ファイルポインタ
@param key  検索する文字列．
@return     アイテムを格納したリストへのポインタ．失敗した場合は NULL
*/
tList*  bvh_find_line(FILE* fp, const char* key)
{
    if (fp==NULL || key==NULL) return NULL;

    tList* list = bvh_get_seq_data(fp);

    while (list!=NULL) {
        const char* token = (const char*)list->ldat.key.buf;
        if (token!=NULL && !strcasecmp(token, key)) return list;

        del_tList(&list);
        list = bvh_get_seq_data(fp);
    }

    return NULL;
}


/**
関節のツリー pp（姉妹ノードと子孫を含む）のチャンネル数の合計を返す．

@param  pp  関節の木
@return pp とその姉妹，子孫のチャンネルの合計．NULL の場合は 0
*/
int  bvh_count_channels(tTree* pp)
{
    int cnt = 0;

    if (pp==NULL) return 0;
    while(pp->esis!=NULL) pp = pp->esis;

    do {
        cnt += pp->ldat.lv;
        if (pp->next!=NULL) cnt += bvh_count_channels(pp->next);
        pp = pp->ysis;
    } while(pp!=NULL);

    return cnt;
}


/**
関節のツリー pp（姉妹ノードと子孫を含む）のノードの数を返す．End Site も 1つに数える．

@param  pp  関節の木
@return pp とその姉妹，子孫のノードの数（End Site を含む）．NULL の場合は 0
*/
int  bvh_count_joints(tTree* pp)
{
    int cnt = 0;

    if (pp==NULL) return 0;
    while(pp->esis!=NULL) pp = pp->esis;

    do {
        cnt++;
        if (pp->next!=NULL) cnt += bvh_count_joints(pp->next);
        pp = pp->ysis;
    } while(pp!=NULL);

    return cnt;
}


/**
void  bvh_get_offset(tTree* pp, vector** vect)

OFFSETの値を順に取り出して *vect[] に格納する．

@param pp   Hierarchy データへのポインタ．
@param vect OFFSETを格納する vect[]へのポインタ．vect[]は予め領域を確保しておく．
*/
void  bvh_get_offset(tTree* pp, vector** vect)
{
    if (pp==NULL || vect==NULL || *vect==NULL) return;

    while(pp->esis!=NULL) pp = pp->esis;

    do {
        if (pp->ldat.ptr!=NULL) **vect = *(vector*)pp->ldat.ptr;
        else                    memset(*vect, 0, sizeof(vector));
        (*vect)++;

        if (pp->next!=NULL) bvh_get_offset(pp->next, vect);
        pp = pp->ysis;
    } while(pp!=NULL);

    return;
}


/**
void  bvh_get_parameter(BVHData* bvh)

hierarchy データから joint_num と channelsを設定する．

@param[in,out] bvh  対象の BVHData．hierarchy を先に設定しておくこと．NULL なら何もしない
*/
void  bvh_get_parameter(BVHData* bvh)
{
    if (bvh==NULL || bvh->hierarchy==NULL) return;

    bvh->joint_num = 0;
    bvh->channels  = 0;

    _bvh_recsv_get_parameter(bvh->hierarchy, bvh);    
}


/// bvh_get_parameter() の補助関数．関節とチャンネルの数を再帰的に bvh に加える．
void  _bvh_recsv_get_parameter(tTree* pp, BVHData* bvh)
{
    if (pp==NULL) return;

    while(pp->esis!=NULL) pp = pp->esis;

    do {
        bvh->channels += pp->ldat.lv;
        bvh->joint_num++;

        if (pp->next!=NULL) _bvh_recsv_get_parameter(pp->next, bvh);
        pp = pp->ysis;
    } while(pp!=NULL);

    return;
}


/// インデント（空白 4つ x depth）を出力する．
void  _bvh_space_format(FILE* fp, int depth)
{
    int i;

    for (i=0; i<depth;i++) fprintf(fp, "    ");
}



///////////////////////////////////////////////////////////////////////////////////
// BVH FILE I/O
//

/**
BVHData*  bvh_read_file(const char* fn)

BVH ファイルを読み込む．
@param  fn  ファイル名
@return 読み込んだデータ．要 del_BVHData()．解析の結果は state で確認する．ファイルを開けない場合とメモリ不足の場合は NULL
*/
BVHData*  bvh_read_file(const char* fn)
{
    BVHData* bvh = NULL;

    if (fn==NULL) return NULL;
    FILE* fp = fopen(fn, "r");
    if (fp==NULL) return NULL;

    bvh = bvh_parse_data(fp);
    fclose(fp);

    return bvh;
}


/**
int  bvh_write_file(const char* fn, BVHData* bvh)

BVH ファイルを書き出す．
@param  fn   ファイル名
@param  bvh  書き出すデータ
@retval 0    正常終了
@retval JBXL_ARGS_ERROR    不正な入力データ
@retval JBXL_FILE_OPEN_ERROR    ファイルのオープン失敗
@retval JBXL_BVH_HIERARCHY_ERROR    HIERARCHYデータの書き込み失敗
@retval JBXL_BVH_MOTION_ERROR    MOTIONデータの書き込み失敗
*/
int  bvh_write_file(const char* fn, BVHData* bvh)
{
    if (fn==NULL || bvh==NULL) return JBXL_ARGS_ERROR;
    if (bvh->hierarchy==NULL || bvh->motion==NULL || bvh->state<0) return JBXL_ARGS_ERROR;

    FILE* fp = fopen(fn, "w");
    if (fp==NULL) return JBXL_FILE_OPEN_ERROR;

    int ret = bvh_print_data(fp, bvh);
    fclose(fp);

    return ret;
}


/**
int  bvh_print_data(FILE* fp, BVHData* bvh)

BVH 形式のデータ（HIERARCHY と MOTION）を fp に出力する．

@param  fp   出力先．この関数では閉じない
@param  bvh  出力するデータ
@retval 0     成功．書き込みのエラーは検査しない
@retval 負数  エラー．JBXL_ARGS_ERROR, JBXL_FILE_OPEN_ERROR（fp が NULL）, JBXL_BVH_HIERARCHY_ERROR, JBXL_BVH_MOTION_ERROR
*/
int  bvh_print_data(FILE* fp, BVHData* bvh)
{
    if (bvh==NULL || bvh->hierarchy==NULL || bvh->motion==NULL) return JBXL_ARGS_ERROR;
    if (fp==NULL) return JBXL_FILE_OPEN_ERROR;

    int ret = JBXL_BVH_HIERARCHY_ERROR;

    int hrt = bvh_print_hierarchy(fp, bvh);
    if (hrt>=0) {
        ret = JBXL_BVH_MOTION_ERROR;
        int mrt = bvh_print_motion(fp, bvh);
        if (mrt>=0) ret = 0;
    }

    return ret;
}


/**
BVH の HIERARCHY 部を fp に出力する．成功は 0，引数の誤りは JBXL_ARGS_ERROR．

@param  fp   出力先
@param  bvh  出力するデータ
@retval 0                正常終了
@retval JBXL_ARGS_ERROR  fp，bvh または hierarchy が NULL
*/
int  bvh_print_hierarchy(FILE* fp, BVHData* bvh)
{
    if (fp==NULL || bvh==NULL || bvh->hierarchy==NULL) return JBXL_ARGS_ERROR;

    fprintf(fp, "%s\n", BVH_STR_HIERARCHY);

    int ret = _bvh_recsv_print_hierarchy(fp, bvh->hierarchy);
    fflush(fp);

    return ret;
}


/// bvh_print_hierarchy() の補助関数．関節を再帰的に出力する．常に 0 を返す．
int  _bvh_recsv_print_hierarchy(FILE* fp, tTree* tree)
{
    if (tree!=NULL) {
        while(tree->esis!=NULL) tree = tree->esis;
        do {
            int i;
            tList_data ld = tree->ldat;

            ///////////////
            if (ld.id==BVH_NODE_ROOT || ld.id==BVH_NODE_JOINT || ld.id==BVH_NODE_END) {
                _bvh_space_format(fp, tree->depth-1);

                if      (ld.id==BVH_NODE_ROOT)  fprintf(fp, "%s", BVH_STR_ROOT);
                else if (ld.id==BVH_NODE_JOINT) fprintf(fp, "%s", BVH_STR_JOINT);
                else                           fprintf(fp, "%s", BVH_STR_END);

                // NAME
                if (ld.key.buf!=NULL) fprintf(fp, " %s", ld.key.buf);
                fprintf(fp, "\n");
                _bvh_space_format(fp, tree->depth-1);
                fprintf(fp, "{\n");

                // OFFSET
                _bvh_space_format(fp, tree->depth);
                fprintf(fp, "%s", BVH_STR_OFFSET);
                vector* vect = (vector*)ld.ptr;
                if (vect!=NULL) {
                    fprintf(fp, " %f %f %f\n", vect->x, vect->y, vect->z);
                }
                else {
                    fprintf(fp, " %f %f %f\n", 0.0, 0.0, 0.0);
                }

                // CHANNELS
                if (ld.lv>0 && ld.val.buf!=NULL) {
                    _bvh_space_format(fp, tree->depth);
                    fprintf(fp, "%s %d", BVH_STR_CHANNELS, ld.lv);
                    for (i=0; i<ld.lv*2; i+=2) {
                        if (ld.val.buf[i]=='P') {
                            if      (ld.val.buf[i+1]=='X') fprintf(fp, " %s", BVH_STR_PX);
                            else if (ld.val.buf[i+1]=='Y') fprintf(fp, " %s", BVH_STR_PY);
                            else if (ld.val.buf[i+1]=='Z') fprintf(fp, " %s", BVH_STR_PZ);
                        }
                        else if (ld.val.buf[i]=='R') {
                            if      (ld.val.buf[i+1]=='X') fprintf(fp, " %s", BVH_STR_RX);
                            else if (ld.val.buf[i+1]=='Y') fprintf(fp, " %s", BVH_STR_RY);
                            else if (ld.val.buf[i+1]=='Z') fprintf(fp, " %s", BVH_STR_RZ);
                        }
                    }
                    fprintf(fp, "\n");
                }
            }

            //
            if (tree->next!=NULL) {
                _bvh_recsv_print_hierarchy(fp, tree->next);
            }

            _bvh_space_format(fp, tree->depth-1);
            fprintf(fp, "}\n");

            tree = tree->ysis;
        } while(tree!=NULL);
    }

    return 0;
}


/**
BVH の MOTION 部を fp に出力する．成功は 0，引数の誤りは JBXL_ARGS_ERROR．

@param  fp   出力先
@param  bvh  出力するデータ
@retval 0                正常終了
@retval JBXL_ARGS_ERROR  fp，bvh または motion が NULL
*/
int  bvh_print_motion(FILE* fp, BVHData* bvh)
{
    if (fp==NULL || bvh==NULL || bvh->motion==NULL) return JBXL_ARGS_ERROR;

    fprintf(fp, "%s\n",    BVH_STR_MOTION);
    fprintf(fp, "%s %d\n", BVH_STR_FRAMES,     bvh->frame_num);
    fprintf(fp, "%s %f\n", BVH_STR_FRAME_TIME, bvh->frame_time);

    int i, j;

    for (j=0; j<bvh->frame_num; j++) {
        size_t jpos = (size_t)j*bvh->channels;
        for (i=0; i<bvh->channels; i++) {
            fprintf(fp, "%f ", bvh->motion[jpos+i]);
        }
        fprintf(fp, "\n");
    }

    fflush(fp);

    return 0;
}



///////////////////////////////////////////////////////////////////////////////////
// BVH Parser
//

/**
BVHData*  bvh_parse_data(FILE* fp)

BVH 形式のデータを fp から読み込む．

@param  fp  BVH のファイル．この関数では閉じない
@return 読み込んだデータ．要 del_BVHData()．途中で失敗した場合も，そこまでのデータを返すことがあるので，
        state が JBXL_NORMAL であることを確かめること．
@retval NULL  HIERARCHY 部が無い，または読み込めない，メモリ不足
*/
BVHData*  bvh_parse_data(FILE* fp)
{
    BVHData* bvh = NULL;
    tList*  list = NULL;

    if (fp==NULL) return NULL;

    // Search HIERARCHY
    list = bvh_find_line(fp, BVH_STR_HIERARCHY);
    if (list==NULL) return bvh;
    del_tList(&list);
    
    // HIERARCHY
    bvh = new_BVHData();
    if (bvh==NULL) return NULL;
    bvh->state = JBXL_ERROR;

    bvh->hierarchy = bvh_parse_hierarchy(NULL, fp);    // OFFSET の値が不正な場合も NULL
    if (bvh->hierarchy==NULL) {
        del_BVHData(&bvh);
        return NULL;
    }

    bvh_get_parameter(bvh);

    bvh->offset = (vector*)calloc(bvh->joint_num, sizeof(vector));
    if (bvh->offset==NULL) return bvh;

    vector* vect = bvh->offset;
    bvh_get_offset(bvh->hierarchy, &vect);

    // search MOTION
    list = bvh_find_line(fp, BVH_STR_MOTION);
    if (list==NULL) return bvh;
    del_tList(&list);

    list = bvh_find_line(fp, BVH_STR_FRAMES);
    if (list==NULL) return bvh;
    if (list->next!=NULL && list->next->ldat.key.buf!=NULL) {
        char* end;
        errno = 0;
        long frames = strtol((char*)list->next->ldat.key.buf, &end, 10);
        if (*end=='\0' && frames>0 && frames<=INT_MAX && errno!=ERANGE) {
            bvh->frame_num = (int)frames;
        }
    }
    del_tList(&list);
    if (bvh->frame_num<=0) return bvh;

    list = bvh_find_line(fp, BVH_STR_FRAME);
    if (list==NULL) return bvh;

    tList* time = list->next;
    double rate = 0.0;
    if (time!=NULL && time->next!=NULL && time->ldat.key.buf!=NULL &&
        time->next->ldat.key.buf!=NULL && !strcasecmp(BVH_STR_TIME, (char*)time->ldat.key.buf)) {
        char* value = (char*)time->next->ldat.key.buf;
        char* end;
        double seconds = strtod_c(value, &end);
        if (value!=end && *end=='\0' && isfinite(seconds) && seconds>=0.0) {
            rate = seconds==0.0 ? 30.0 : 1.0/seconds;
            bvh->frame_time = seconds;
        }
    }
    del_tList(&list);
    if (rate>0.0 && rate<=INT_MAX) {
        bvh->framepsec = (int)rate;
        bvh_parse_motion(bvh, fp);
    }

    return bvh;
}


//
/**
void  bvh_parse_motion(BVHData* bvh, FILE* fp)

BVH の MOTION 部のフレームのデータを読み込む．bvh の channels と frame_num を先に設定しておくこと．
読み込めたフレームの数が frame_num に入る．全て読み込めた場合だけ state が JBXL_NORMAL になり，それ以外は JBXL_BVH_MOTION_ERROR になる．

@param[in,out] bvh  データの格納先．NULL なら何もしない
@param         fp   BVH ファイル．MOTION 部の先頭の行（MOTION，Frames，Frame Time）を読み終えた位置にあること
*/
void  bvh_parse_motion(BVHData* bvh, FILE* fp)
{
    if (bvh==NULL || fp==NULL) return;

    int frames = bvh->frame_num;
    bvh->state = JBXL_BVH_MOTION_ERROR;
    bvh->frame_num = 0;
    free(bvh->motion);
    bvh->motion = NULL;
    if (bvh->channels<=0 || frames<=0) return;

    size_t channels = (size_t)bvh->channels;
    if ((size_t)frames>SIZE_MAX/sizeof(double)/channels) return;
    bvh->motion = (double*)malloc((size_t)frames*channels*sizeof(double));
    if (bvh->motion==NULL) return;

    while (bvh->frame_num<frames) {
        tList* list = bvh_get_seq_data(fp);
        if (list==NULL) break;

        tList* token = list;
        size_t index = 0;
        double* frame = bvh->motion + (size_t)bvh->frame_num*channels;
        while (index<channels && token!=NULL && token->ldat.key.buf!=NULL) {
            char* value = (char*)token->ldat.key.buf;
            char* end;
            double sample = strtod_c(value, &end);     // ロケールに依存しない変換ができない場合は end==value
            if (end==value || *end!='\0' || !isfinite(sample)) break;
            frame[index++] = sample;
            token = token->next;
        }
        int complete = (index==channels && token==NULL);
        del_tList(&list);
        if (!complete) break;
        bvh->frame_num++;
    }
    if (bvh->frame_num==frames) bvh->state = JBXL_NORMAL;
    else if (bvh->frame_num==0) {
        free(bvh->motion);
        bvh->motion = NULL;
    }
}


/// OFFSET の値 (トークン) を変換する．トークンが無い場合は 0.0 のまま（従来どおり）．数値でない等の場合は *err=TRUE
static void  _bvh_offset_value(tList* lt, double* val, int* err)
{
    if (lt==NULL || lt->ldat.key.buf==NULL) return;
    if (!str_to_double_finite((char*)lt->ldat.key.buf, val)) *err = TRUE;
}


static tTree*  _bvh_parse_hierarchy(tTree* tree, FILE* fp, int* err);


/**
tTree*  bvh_parse_hierarchy(tTree* tree, FILE* fp)

BVH の HIERARCHY の部分を読んで木構造にする．tree が NULL の場合は新しい木を作る．

@param  tree  追加先の木．NULL の場合は新しい木を作る
@param  fp    BVH ファイル
@return 木のトップ．OFFSET の値が数値でない，有限でない，又はロケールに依存しない変換ができない場合は NULL
        （tree が NULL の場合は作った木を削除する．tree を指定した場合は，追加したノードは tree に残る）．
*/
tTree*  bvh_parse_hierarchy(tTree* tree, FILE* fp)
{
    int err = FALSE;
    tTree* top = _bvh_parse_hierarchy(tree, fp, &err);
    if (err) {
        if (tree==NULL) del_tTree(&top);
        return NULL;
    }
    return top;
}


//
static tTree*  _bvh_parse_hierarchy(tTree* tree, FILE* fp, int* err)
{
    int    endf = FALSE;
    tTree* next = NULL;
    //
    tList* list = bvh_get_seq_data(fp);

    while (list!=NULL) {
        //
        char* cmp = (char*)list->ldat.key.buf;
        if (cmp!=NULL) {
            //
            // ROOT
            if (!strcasecmp(cmp, BVH_STR_ROOT)) {
                endf = TRUE;
                if (list->next==NULL) {
                    next = add_tTree_node_bystr(tree, BVH_NODE_ROOT, 0, "", NULL, NULL, 0);
                    if (tree==NULL) tree = next;
                }
                else {
                    next = add_tTree_node_bystr(tree, BVH_NODE_ROOT, 0, (char*)list->next->ldat.key.buf, NULL, NULL, 0);
                    if (tree==NULL) tree = next;
                }
            }

            //
            // JOINT
            else if (!strcasecmp(cmp, BVH_STR_JOINT)) {
                if (list->next==NULL) {
                    next = add_tTree_node_bystr(tree, BVH_NODE_JOINT, 0, "", NULL, NULL, 0);
                    if (tree==NULL) tree = next;
                }
                else {
                    next = add_tTree_node_bystr(tree, BVH_NODE_JOINT, 0, (char*)list->next->ldat.key.buf, NULL, NULL, 0);
                    if (tree==NULL) tree = next;
                }
            }

            //
            // END
            else if (!strcasecmp(cmp, BVH_STR_END)) {
                if (list->next==NULL) {
                    next = add_tTree_node_bystr(tree, BVH_NODE_END, 0, "", NULL, NULL, 0);
                }
                else {
                    next = add_tTree_node_bystr(tree, BVH_NODE_END, 0, (char*)list->next->ldat.key.buf, NULL, NULL, 0);
                }
            }

            //
            // OFFSET
            else if (tree!=NULL && !strcasecmp(cmp, BVH_STR_OFFSET)) {
                //
                vector offset = {0.0, 0.0, 0.0, 0.0};
                tList* lt = list->next;
                _bvh_offset_value(lt, &offset.x, err);     // 数値でない値は 0.0 にせず，エラーにする
                if (lt!=NULL) lt = lt->next;
                _bvh_offset_value(lt, &offset.y, err);
                if (lt!=NULL) lt = lt->next;
                _bvh_offset_value(lt, &offset.z, err);

                if (tree->ldat.ptr==NULL) tree->ldat.ptr = malloc(sizeof(offset));
                if (tree->ldat.ptr!=NULL) {
                    *(vector*)tree->ldat.ptr = offset;
                    tree->ldat.sz = sizeof(offset);
                }
            }

            //
            // CHANNELS
            else if (tree!=NULL && !strcasecmp(cmp, BVH_STR_CHANNELS)) {
                //
                int i, num = 0;
                tList*  lt = list;

                if (lt->next!=NULL) {
                    lt = lt->next;
                    if (lt->ldat.key.buf!=NULL) {
                        char* end;
                        errno = 0;
                        long count = strtol((char*)lt->ldat.key.buf, &end, 10);
                        if (*end=='\0' && count>0 && count<=INT_MAX && errno!=ERANGE) num = (int)count;
                    }
                }
                tree->ldat.lv = 0;
                free_Buffer(&tree->ldat.val);
                
                //
                if (num>0) {
                    Buffer channel = make_Buffer(13);    // strlen("PXPYPZRXRYRZ") + 1
                    int    added   = channel.buf!=NULL ? 0 : -1;

                    for (i=0; i<num && lt->next!=NULL && added>=0; i++) {
                        if (lt->next->ldat.key.buf!=NULL) {
                            lt = lt->next;
                            if      (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_PX)) {
                                added = cat_s2Buffer("PX", &channel);
                            }
                            else if (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_PY)) {
                                added = cat_s2Buffer("PY", &channel);
                            }
                            else if (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_PZ)) {
                                added = cat_s2Buffer("PZ", &channel);
                            }
                            else if (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_RX)) {
                                added = cat_s2Buffer("RX", &channel);
                            }
                            else if (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_RY)) {
                                added = cat_s2Buffer("RY", &channel);
                            }
                            else if (!strcasecmp((char*)lt->ldat.key.buf, BVH_STR_RZ)) {
                                added = cat_s2Buffer("RZ", &channel);
                            }
                        }
                    }
                
                    if (added<0) {                  // メモリ不足．チャンネル無しとして扱う（チャンネル数と値を一致させる）
                        free_Buffer(&channel);
                    }
                    else {
                        tree->ldat.lv = channel.vldsz/2;
                        tree->ldat.val = channel;
                    }
                }
            }
    
            //
            else if (!strcmp(cmp, "{")) {
                if (next!=NULL) {
                    _bvh_parse_hierarchy(next, fp, err);
                    if (endf) {
                        del_tList(&list);
                        return tree;
                    }
                }
            }
    
            //
            else if (!strcmp(cmp, "}")) {
                del_tList(&list);
                return tree;
            }
        }

        del_tList(&list);
        list = bvh_get_seq_data(fp);
    }

    return tree;
}


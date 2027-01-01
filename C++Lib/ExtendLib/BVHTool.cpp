/**
@brief    BVH 形式のモーションデータの読み書きと，ジョイントの位置・回転の取り出しを行うクラス CBVHTool の実装
@file     BVHTool.cpp
@author   Fumi.Iseki (C)

ファイルの解析には C 言語の bvh_tool を使用する．チャンネルの順序に従ってオイラー角をクォータニオンに変換する．
*/

#include  "BVHTool.h"

#include  <cmath>
#include  <string>


using namespace jbxl;


/////////////////////////////////////////////////////////////////////////////////////

CBVHTool::~CBVHTool(void)
{ 
    DEBUG_INFO("INFO: DESTRUCTOR: CBVHTool");

    free_data();
}


void  CBVHTool::init()
{
    // BVHData
    joint_num   = 0;    // 関節の数（End Site を含まない）
    frame_num   = 0;    // フレームの数
    frame_time  = 0.0;  // フレーム間の時間 s
    framepsec   = 0;    // FPS
    channels    = 0;    // 総チャンネル数．チャンネル数の合計．モーションデータの数．
    state       = 0;    // データの状態
    
    hierarchy   = NULL; // 関節部のツリーデータへのポインタ．上記参照．
    motion      = NULL; // MOTION データへのポインタ channels*frame_num
    offset      = NULL; // 関節のOFFSET
    //
    channel_num = NULL;
    channel_idx = NULL;
    joint_name  = NULL;

    flex_joint  = init_Buffer();
}


void  CBVHTool::free_data(void)
{
    clear_data();
    state       = 0;
    joint_num   = 0;
    channels    = 0;
    frame_num   = 0;
    frame_time  = 0.0;
    framepsec   = 0;

    if (hierarchy!=NULL) {
        del_tTree(&hierarchy);
        hierarchy = NULL;
    }
    if (motion!=NULL) {
        free(motion);
        motion = NULL;
    }
    if (offset!=NULL) {
        free(offset);
        offset = NULL;
    }
}


void  CBVHTool::clear_data(void)
{
    if (joint_name!=NULL) {
        for (int j=0; j<joint_num; j++) {
            free_Buffer(&joint_name[j]);
        }
        free(joint_name);
    }
    joint_name = NULL;

    if (channel_num!=NULL) {
        free(channel_num);
        channel_num = NULL;
    }

    if (channel_idx!=NULL) {
        free(channel_idx);
        channel_idx = NULL;
    }

    free_Buffer(&flex_joint);
}


/**
bvh の内容をこのオブジェクトに移す．データは複製せずポインタを共有する．

@param  bvh  元のデータ．NULL なら何もしない
*/
void  CBVHTool::copy_bvh_data(BVHData* bvh)
{
    if (bvh==NULL) return;

    joint_num   = bvh->joint_num;
    frame_num   = bvh->frame_num;
    frame_time  = bvh->frame_time;
    framepsec   = bvh->framepsec;
    channels    = bvh->channels;
    state       = bvh->state;
    
    hierarchy   = bvh->hierarchy;
    motion      = bvh->motion;
    offset      = bvh->offset;
}


/**
このオブジェクトの内容を BVHData にして返す．データは複製せずポインタを共有するので，戻り値のデータは解放しないこと．

@return このオブジェクトとポインタを共有する BVHData
*/
BVHData  CBVHTool::setback_bvh_data(void)
{
    BVHData bvh;

    set_offset();

    bvh.joint_num   = joint_num;
    bvh.frame_num   = frame_num;
    bvh.frame_time  = frame_time;
    bvh.framepsec   = framepsec;
    bvh.channels    = channels;
    bvh.state       = state;
    
    bvh.hierarchy   = hierarchy;
    bvh.motion      = motion;
    bvh.offset      = offset;

    return bvh;
}



/////////////////////////////////////////////////////////////////////////////////////////
//

/**
BVH ファイルを読み込む．成功すれば TRUE．失敗した場合は FALSE で，理由は state に入る．

@param  fname  ファイル名
@retval TRUE   成功
@retval FALSE  失敗
*/
BOOL  CBVHTool::readFile(char* fname)
{
    state = BVH_ERR_INVLD_ARGS;
    if (fname==NULL || fname[0]=='\0') return FALSE;

    unsigned long int sz = file_size(fname);
    if (sz==0) return FALSE;

    state = BVH_ERR_FAIL_FOPEN;
    FILE* fp = fopen(fname, "r");
    if (fp==NULL) return FALSE;

    BOOL ret = readBVH(fp);
    fclose(fp);

    return ret;
}

    
/**
開いている BVH ファイルを読み込む．失敗した理由は state に入る．

@param  fp  BVH ファイル．この関数では閉じない
@retval TRUE   成功
@retval FALSE  失敗
*/
BOOL  CBVHTool::readBVH(FILE* fp)
{
    state = BVH_ERR_INVLD_ARGS;
    if (fp==NULL) return FALSE;

    state = BVH_ERR_FAIL_OP;
    BVHData* ptr = bvh_read_data(fp);
    if (ptr==NULL) return FALSE;
    if (ptr->state!=JBXL_NORMAL && ptr->state!=0) {
        state = ptr->state;
        del_BVHData(&ptr);
        return FALSE;
    }

    free_data();
    copy_bvh_data(ptr);
    free(ptr);
    state = 0;
    get_bvh_params();

    return TRUE;
}


/**
BVH ファイルに書き出す．失敗した理由は state に入る．

@param  fname  ファイル名
@retval TRUE   成功
@retval FALSE  失敗
*/
BOOL  CBVHTool::writeFile(char* fname)
{
    state = BVH_ERR_INVLD_ARGS;
    if (fname==NULL || fname[0]=='\0') return FALSE;

    state = 0;
    BVHData bvh_data = setback_bvh_data();
    state = bvh_write_file(fname, &bvh_data);
    if (state!=0) return FALSE;

    return TRUE;
}


/**
BOOL  CBVHTool::writeMultiFile(char* fname, int sec, int space)

BVHをフレーム境界で分割して出力する．のりしろを指定すると出力時間は sec を超えることがある．

@param fname  出力ファイル名のベース．拡張子の前に _00 から番号を付ける（最大99ファイル）．
@param sec    のりしろを除いた分割時間（秒）．
@param space  のりしろのフレーム数．
@retval TRUE  成功
@retval FALSE 失敗
*/
BOOL  CBVHTool::writeMultiFile(char* fname, int sec, int space)
{
    state = BVH_ERR_INVLD_ARGS;
    if (fname==NULL || fname[0]=='\0') return FALSE;

    if (sec<=0 || space<0 || frame_num<=0 || !std::isfinite(frame_time) || frame_time<=0.0) return FALSE;

    double framesPerPart = sec/frame_time;
    if (framesPerPart<1.0) return FALSE;
    int echfrm = framesPerPart>=frame_num ? frame_num : (int)framesPerPart;
    int num = 1 + (frame_num - 1)/echfrm;
    if (num>99) return FALSE;

    //
    if (hierarchy==NULL || motion==NULL || channel_num==NULL || channels<=0) return FALSE;

    const std::string path(fname);
    const size_t dot = path.find_last_of('.');
    const size_t separator = path.find_last_of("/\\");
    const size_t ext = dot!=std::string::npos && (separator==std::string::npos || dot>separator)
                     ? dot : path.size();
    const std::string base = path.substr(0, ext);
    const std::string suffix = path.substr(ext);

    state = 0;
    BVHData bvh_data = setback_bvh_data();

    for (int i=0; i<num; i++) {
        //
        char number[4] = {'_', (char)('0' + i/10), (char)('0' + i%10), '\0'};
        const std::string output = base + number + suffix;
        int outfrm = i*echfrm;                          // 今まで出力した有効フレーム数

        int available = frame_num - outfrm;
        int partFrames = Min(echfrm, available);
        bvh_data.frame_num = partFrames + Min(space, available - partFrames);
        bvh_data.motion = motion + (size_t)outfrm*channels;

        double root[6];
        bool adjustRoot = i!=0 && space>0 && channel_num[0]==6;
        if (i!=0 && space>0) {
            bvh_data.frame_num++;
            bvh_data.motion -= channels;
            if (adjustRoot) {
                memcpy(root, bvh_data.motion, sizeof(root));
                memcpy(bvh_data.motion, motion, 3*sizeof(double));
                memset(bvh_data.motion + 3, 0, 3*sizeof(double));
            }
        }

        state = bvh_write_file(output.c_str(), &bvh_data);
        if (adjustRoot) memcpy(bvh_data.motion, root, sizeof(root));
        if (state!=0) break;
    }
    
    if (state!=0) return FALSE;
    return TRUE;
}


/**
内容を BVH 形式で fp に書き出す．失敗した理由は state に入る．

@param  fp  出力先．この関数では閉じない
@retval TRUE   成功
@retval FALSE  失敗
*/
BOOL  CBVHTool::printBVH(FILE* fp)
{
    state = BVH_ERR_INVLD_ARGS;
    if (fp==NULL) return FALSE;

    state = 0;
    BVHData bvh_data = setback_bvh_data();
    state = bvh_print_data(fp, &bvh_data);
    if (state!=0) return FALSE;

    return TRUE;
}


void  CBVHTool::setHierarchy(tTree* hrchy)
{
    free_data();

    hierarchy = hrchy;
    joint_num = bvh_count_joints(hierarchy);
    channels  = bvh_count_channels(hierarchy);

    get_bvh_params();
}


void  CBVHTool::set_offset(void)
{
    if (offset==NULL) return;

    int jnum = 0;
    _set_offset(hierarchy, &jnum);
}


void  CBVHTool::_set_offset(tTree* tree, int* jnum)
{
   if (tree!=NULL) {
        while(tree->esis!=NULL) tree = tree->esis;
  
        do {
            tList_data* ld = &(tree->ldat);

            /////////////////////////////////////////
            if (ld->ptr==NULL) {
                ld->sz  = sizeof(vector);
                ld->ptr = (void*)malloc(ld->sz);
                if (ld->ptr==NULL) return;
                memset(ld->ptr, 0, ld->sz);
            }
            *((vector*)ld->ptr) = offset[*jnum];
            (*jnum)++;
            /////////////////////////////////////////

            if (tree->next!=NULL) _set_offset(tree->next, jnum);
            tree = tree->ysis;
            //
        } while(tree!=NULL);
    }
    return;
}



/////////////////////////////////////////////////////////////////////////////////////////
//

/**
CBVHTool::get_bvh_params()

既存の hierarchyデータから以下のデータを得る．
    channel_num, channel_idx, flex_joint, joint_name
*/
void  CBVHTool::get_bvh_params()
{
    size_t  len = sizeof(int)*joint_num;
    channel_num = (int*)malloc(len);
    channel_idx = (int*)malloc(len);
    if (channel_num!=NULL) memset(channel_num, 0, len);
    if (channel_idx!=NULL) memset(channel_idx, 0, len);
    //
    if (channel_num==NULL || channel_idx==NULL) {
        if (channel_num!=NULL) free(channel_num);
        if (channel_idx!=NULL) free(channel_idx);
        channel_num = NULL;
        channel_idx = NULL;
        return;
    }
    //
    flex_joint = make_Buffer(joint_num*6);
    joint_name = (Buffer*)malloc(sizeof(Buffer)*joint_num);
    if (flex_joint.buf==NULL || joint_name==NULL) {     // 一部だけ確保された状態にしない
        free(channel_num);
        free(channel_idx);
        channel_num = NULL;
        channel_idx = NULL;
        free_Buffer(&flex_joint);
        if (joint_name!=NULL) free(joint_name);
        joint_name = NULL;
        return;
    }
    memset(joint_name, 0, sizeof(Buffer)*joint_num);

    int* ch = channel_num;
    Buffer* jn = joint_name;

    _get_bvh_params(hierarchy, &ch, &jn);

    channel_idx[0] = 0;
    for (int j=1; j<joint_num; j++) {
        channel_idx[j] = channel_idx[j-1] + channel_num[j-1];   
    }
    return;
}


void  CBVHTool::_get_bvh_params(tTree* tree, int** ch, Buffer** jn)
{
    if (tree!=NULL) {
        while(tree->esis!=NULL) tree = tree->esis;
  
        do {
            tList_data ld = tree->ldat;

            /////////////////////////////////////////
            if ((*ch)!=NULL) {
                **ch = ld.lv;
                (*ch)++;
            }
            cat_Buffer(&ld.val, &flex_joint);

            **jn = dup_Buffer(ld.key);
            (*jn)++;
            /////////////////////////////////////////

            if (tree->next!=NULL) {
                _get_bvh_params(tree->next, ch, jn);
            }
            tree = tree->ysis;
            //
        } while(tree!=NULL);
    }
    return;
}



/////////////////////////////////////////////////////////////////////////////////////////
//

/**
bool  CBVHTool::hasMotionParams(void)

getPosData(), getQuaternion() に必要なデータが揃っていて，各関節のチャンネルが
チャンネル種別 (flex_joint) と 1フレーム分のモーションデータの範囲に収まっているか？

@retval true   揃っている
@retval false  揃っていない
*/
bool  CBVHTool::hasMotionParams(void)
{
    if (joint_num<=0 || channels<=0 || motion==NULL) return false;
    if (channel_num==NULL || channel_idx==NULL || flex_joint.buf==NULL) return false;

    for (int j=0; j<joint_num; j++) {
        if (channel_num[j]<0 || channel_idx[j]<0) return false;
        int end = channel_idx[j] + channel_num[j];
        if (end>channels || end*2>flex_joint.vldsz) return false;
    }
    return true;
}


Vector<double>*  CBVHTool::getPosData(int frame)
{
    if (frame<0 || frame>=frame_num) return NULL;
    if (!hasMotionParams()) return NULL;

    Vector<double>* vect = newArray<Vector<double> >(joint_num);     // 各要素は下で set() する
    if (vect==NULL) return NULL;

    int frm = frame*channels;

    for (int j=0; j<joint_num; j++) {
        //
        BOOL  exstf = FALSE;
        int   chnum = channel_num[j];
        int   index = channel_idx[j];
        char* tpchr = (char*)&flex_joint.buf[index*2];
        int   chrem = 0;                    // 'P' 以降のこの関節のチャンネル数

        for (int i=0; i<chnum; i++) {
            if (tpchr[i*2]=='P') {
                exstf = TRUE;
                index = frm + index + i;
                tpchr+= i*2;
                chrem = chnum - i;
                break;
            }
        }
        //
        vect[j].set(0.0, 0.0, 0.0);

        if (exstf) {
            for (int k=0; k<3 && k<chrem; k++) {
                int k2 = k*2;
                if (tpchr[k2]=='P') {
                    if      (tpchr[k2+1]=='X') vect[j].x = motion[index+k];
                    else if (tpchr[k2+1]=='Y') vect[j].y = motion[index+k];
                    else if (tpchr[k2+1]=='Z') vect[j].z = motion[index+k];
                }
            }
        }
    }
    return vect;
}


Quaternion<double>*  CBVHTool::getQuaternion(int frame)
{
    if (frame<0 || frame>=frame_num) return NULL;
    if (!hasMotionParams()) return NULL;

    Quaternion<double>* quat = newArray<Quaternion<double> >(joint_num);  // 各要素は下で set() する
    if (quat==NULL) return NULL;

    Vector<double> ex(1.0, 0.0, 0.0, 1.0);  
    Vector<double> ey(0.0, 1.0, 0.0, 1.0);  
    Vector<double> ez(0.0, 0.0, 1.0, 1.0);
    
    double d2r = PI/180.0;
    int frm = frame*channels;
    //
    for (int j=0; j<joint_num; j++) {
        //
        BOOL  exstf = FALSE;
        int   chnum = channel_num[j];
        int   index = channel_idx[j];
        char* tpchr = (char*)&flex_joint.buf[index*2];

        quat[j].set(1.0, 0.0, 0.0, 0.0, 1.0);
        //
        int chfwd = 0;
        for (int i=0; i<chnum; i++) {
            if (tpchr[i*2]=='R') {
                exstf = TRUE;               // 回転用データの存在
                index = frm + index + i;    // MOTION データの位置
                tpchr+= i*2;                // チャンネルインデックスの位置
                chfwd = i;                  // 処理済チャンネル数
                break;
            }
        }
        //
        if (exstf) {
            Quaternion<double> q1(1.0, 0.0, 0.0, 0.0, 1.0);
            Quaternion<double> q2(1.0, 0.0, 0.0, 0.0, 1.0);
            Quaternion<double> q3(1.0, 0.0, 0.0, 0.0, 1.0);
            
            // X->Y, Y->Z, Z->X
            double th = motion[index]*d2r;
            if      (tpchr[1]=='X') q3.setRotation(th, ey); 
            else if (tpchr[1]=='Y') q3.setRotation(th, ez);
            else if (tpchr[1]=='Z') q3.setRotation(th, ex);

            chnum = chnum - chfwd - 1;  // 残りの回転用チャンネル数
            if (chnum>0 && tpchr[2]=='R') {
                th = motion[index+1]*d2r;
                if      (tpchr[3]=='X') q2.setRotation(th, ey);
                else if (tpchr[3]=='Y') q2.setRotation(th, ez);
                else if (tpchr[3]=='Z') q2.setRotation(th, ex);

                chnum--;
                if (chnum>0 && tpchr[4]=='R') {
                    th = motion[index+2]*d2r;
                    if      (tpchr[5]=='X') q1.setRotation(th, ey);
                    else if (tpchr[5]=='Y') q1.setRotation(th, ez);
                    else if (tpchr[5]=='Z') q1.setRotation(th, ex);
                }
            }
            quat[j] = q3*q2*q1;
        }
    }
    return quat;
}


Vector<double>*  CBVHTool::getPosOffset(void)
{
    if (offset==NULL || joint_num<=0) return NULL;

    Vector<double>* vect = newArray<Vector<double> >(joint_num);
    if (vect==NULL) return NULL;

    for (int j=0; j<joint_num; j++) {
        vector vt = offset[j];
        vect[j].init(0.0);      // 従来のゼロ埋めと同じ値 (信頼度 0)
        vect[j].x = vt.x;
        vect[j].y = vt.y;
        vect[j].z = vt.z;
        vect[j].n = vt.n;
    }
    return vect;
}



////////////////////////////////////////////////////////////////////////////
// Pending

/*
Matrix<double>*  CBVHTool::getRotMatrix(int frame)
{
    if (frame<0 || frame>=frame_num) return NULL;

    size_t len = sizeof(Matrix<double>)*joint_num;
    Matrix<double>* mtrx = (Matrix<double>*)malloc(len);
    if (mtrx==NULL) return NULL;
    memset(mtrx, 0, len);

    double d2r = PI/180.0;
    int frm = frame*bvh_data->channels;

    for (int j=0; j<joint_num; j++) {
        //
        BOOL  exstf = FALSE;
        int   chnum = channel_num[j];
        int   index = channel_idx[j];
        char* tpchr = (char*)&flex_joint.buf[index*2];

        for (int i=0; i<chnum; i++) {
            if (tpchr[i*2]=='R') {
                exstf = TRUE;
                index = frm + index + i;
                tpchr+= i*2;
                break;
            }
        }
        if (exstf) {
            if (tpchr[2]!='R' || tpchr[4]!='R') {
                exstf = FALSE;  // not supported
            }
        }

        if (exstf) {
            //
            Vector<double> e;

            if (tpchr[1]=='X' && tpchr[3]=='Y' && tpchr[5]=='Z') {
                // ZYX -> XZY
                PRINT_MESG("WARNING: CBVHTool::getRotMatrix: Not Implemeted Function is called. XYZ\n");
                mtrx[j].init(2, 3, 3);
            }

            else if (tpchr[1]=='X' && tpchr[3]=='Z' && tpchr[5]=='Y') {
                // YZX -> ZXY
                PRINT_MESG("WARNING: CBVHTool::getRotMatrix: Not Implemeted Function is called. XZY\n");
                mtrx[j].init(2, 3, 3);
            }

            else if (tpchr[1]=='Y' && tpchr[3]=='X' && tpchr[5]=='Z') {
                // ZXY -> XYZ
                e.z = bvh_data->motion[index]  *d2r;
                e.y = bvh_data->motion[index+1]*d2r;
                e.x = bvh_data->motion[index+2]*d2r;
                mtrx[j] = EulerXYZ2RotMatrix(e);
            }

            else if (tpchr[1]=='Y' && tpchr[3]=='Z' && tpchr[5]=='X') {
                // XZY -> YXZ 
                PRINT_MESG("WARNING: CBVHTool::getRotMatrix: Not Implemeted Function is called. YZX\n");
                mtrx[j].init(2, 3, 3);
            }

            else if (tpchr[1]=='Z' && tpchr[3]=='X' && tpchr[5]=='Y') {
                // YXZ -> ZYX 
                e.x = bvh_data->motion[index]  *d2r;
                e.y = bvh_data->motion[index+1]*d2r;
                e.z = bvh_data->motion[index+2]*d2r;
                mtrx[j] = EulerZYX2RotMatrix(e);
            }

            else if (tpchr[1]=='Z' && tpchr[3]=='Y' && tpchr[5]=='X') {
                // XYZ -> YZX
                PRINT_MESG("WARNING: CBVHTool::getRotMatrix: Not Implemeted Function is called. ZYX\n");
                mtrx[j].init(2, 3, 3);
            }

            else {
                mtrx[j].init(2, 3, 3);      // 3x3行列
            }
        }
        else {
            mtrx[j].init(2, 3, 3);          // 3x3行列
        }
    }
    return mtrx;
}

*/


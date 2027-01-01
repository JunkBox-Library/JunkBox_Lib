/**
@brief    CBVHTool で BVH ファイルを読み込み，チャンネルの数，名前，ジョイント数を表示する試験プログラム
@file     bvh.cpp

引数を省略した場合は，カレントディレクトリの PSI_Pose.bvh を読み込む．
*/

#include "BVHTool.h"

using namespace jbxl;


int main(int argc, char** argv)
{
    // 引数が無ければカレントディレクトリの PSI_Pose.bvh を読む
    const char* fname = (argc>=2) ? argv[1] : "PSI_Pose.bvh";

    CBVHTool* bvh = new CBVHTool();

    if (!bvh->readFile((char*)fname)) {
        fprintf(stderr, "Cannot read BVH file %s\n", fname);
        delete(bvh);
        return 1;
    }

//  bvh->printBVH(stdout);

    for (int i=0; i<bvh->joint_num; i++) {
        printf("%2d ", bvh->channel_num[i]);
    }
    printf("\n");

    for (int i=0; i<bvh->joint_num; i++) {
        printf("%2d ", bvh->channel_idx[i]);
    }
    printf("\n");
/*
    printf("\n==> %s\n", bvh->flex.buf);
*/
    printf("joints ==> %d\n", bvh->joint_num);

    // getPosOffset(), getPosData(), getQuaternion() の戻り値は new[] で確保されるので delete[] で解放する
    int ret = 0;
    printf("\n");
    Vector<>* vect = bvh->getPosOffset();
    if (vect!=NULL) {
        for (int i=0; i<bvh->joint_num; i++) {
            printf("%d  (%f, %f, %f)\n", i, vect[i].x, vect[i].y, vect[i].z);
        }
        delete[] vect;
    }
    else ret = 1;

    printf("\n");
    int frame = bvh->frame_num - 1;             // PSI_Pose.bvh では 29 (最後のフレーム)
    vect = bvh->getPosData(frame);
    if (vect!=NULL) {
        for (int i=0; i<bvh->joint_num; i++) {
            printf("%d  (%f, %f, %f)\n", i, vect[i].x, vect[i].y, vect[i].z);
        }
        delete[] vect;
    }
    else ret = 1;

    printf("\n");
    Quaternion<>* quat = bvh->getQuaternion(bvh->frame_num>1 ? 1 : 0);
    if (quat!=NULL) {
        for (int j=0; j<bvh->joint_num; j++) {
            printf("%2d: (%f, %f, %f) %f \n", j, quat[j].x, quat[j].y, quat[j].z, quat[j].s);
        }
        delete[] quat;
    }
    else ret = 1;

    printf("\n");
    for (int j=0; j<bvh->joint_num; j++) {
        printf("%2d: %s\n", j, bvh->joint_name[j].buf);
    }

    delete(bvh);
    return ret;
}

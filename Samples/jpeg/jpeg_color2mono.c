/**
@brief    JPEG 画像をグレースケールに変換し，SUN Raster と JPEG に保存するサンプルプログラム
@file     jpeg_color2mono.c
*/

#include  "jpeg_tool.h"
#include  "gio.h"

/*
  XX.jpg (カラーまたはグレースケール) を読み込み，濃度を 0〜255 に正規化した
  グレースケール画像を X.im8 (SUN RASTER) と X.jpg に保存する．
*/

int main(void)
{
    JPEGImage jp;
    WSGraph   vp, gp;
    int  i, ret;

    jp = read_jpeg_file("XX.jpg");
    if (jp.gp==NULL) {
        print_message("fail read XX.jpg!!\n");
        exit(1);
    }
    vp = JPEGImage2WSGraph(jp);
    free_JPEGImage(&jp);
    if (vp.gp==NULL) {
        print_message("fail convert XX.jpg to WSGraph!! (%d)\n", vp.state);
        exit(1);
    }

    // 成分数: 1 はグレースケール，3 は RGB．それ以外 (4成分の CMYK など) は扱わない．
    if (vp.zs!=1 && vp.zs!=3) {
        print_message("unsupported number of color components = %d\n", vp.zs);
        free_WSGraph(&vp);
        exit(1);
    }

    gp = make_WSGraph(vp.xs, vp.ys, 1);
    if (gp.gp==NULL) {
        print_message("no more memory!!\n");
        free_WSGraph(&vp);
        exit(1);
    }

    int ps  = gp.xs*gp.ys;
    int max = 0;
    int min = 0;
    for (i=0; i<ps; i++) {
        if (vp.zs==1) gp.gp[i] = vp.gp[i];
        else          gp.gp[i] = (vp.gp[i] + vp.gp[i+ps] + vp.gp[i+ps*2])/3;
        if (i==0) max = min = gp.gp[0];
        max = Max(max, gp.gp[i]);
        min = Min(min, gp.gp[i]);
    }
    free_WSGraph(&vp);

    print_message("max = %d, min = %d\n", max, min);
    if (max>min) {
        for (i=0; i<ps; i++) {
            gp.gp[i] = (sWord)(255*(gp.gp[i]-min)/(max-min));
        }
    }
    // max==min (全画素が同じ値) の場合は正規化しない．

    ret = write_ras_file("X.im8", gp);
    if (ret!=0) {
        print_message("fail write X.im8!! (%d)\n", ret);
        free_WSGraph(&gp);
        exit(1);
    }

    jp = WSGraph2JPEGImage(gp);
    free_WSGraph(&gp);
    if (jp.gp==NULL) {
        print_message("fail convert WSGraph to JPEGImage!! (%d)\n", jp.state);
        exit(1);
    }

    ret = write_jpeg_file("X.jpg", &jp, 0);
    free_JPEGImage(&jp);
    if (ret!=0) {
        print_message("fail write X.jpg!! (%d)\n", ret);
        exit(1);
    }

    return 0;
}

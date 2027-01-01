/**
@brief    AffineTrans の成分から変換行列を計算し，成分と行列の関係を確認する試験プログラム
@file     rot7.cpp
*/

#include "common++.h"
#include "Rotation.h"
#include "AffineTrans.h"


int main()
{
    using namespace jbxl;
    printf("\n");

    AffineTrans<> affine;

    affine.setScale(1.0, 2.0, 3.0);
    affine.setShift(4.0, 5.0, 6.0);
    Quaternion<> qut;
    qut.setRotation(PI_DIV6, Vector<>(1.0, 1.0, 1.0));    // (1,1,1) 軸周りに 30度 (以前の setRotate(角度, 軸))
    affine.setRotation(qut);
    affine.computeMatrix();

    PRINT_MESG("Affine 成分");
    PRINT_MESG("Scale = %lf %lf %lf\n", affine.getScaleX(), affine.getScaleY(), affine.getScaleZ());
    PRINT_MESG("Shift = %lf %lf %lf\n", affine.getShiftX(), affine.getShiftY(), affine.getShiftZ());
    PRINT_MESG("Rotat = %lf %lf %lf %lf\n", affine.getRotationS(), affine.getRotationX(), affine.getRotationY(), affine.getRotationZ());
    PRINT_MESG("\n");

    PRINT_MESG("MATRIX\n");
    PRINT_MESG("%lf %lf %lf %lf\n", affine.element(1,1), affine.element(1,2), affine.element(1,3),affine.element(1,4));
    PRINT_MESG("%lf %lf %lf %lf\n", affine.element(2,1), affine.element(2,2), affine.element(2,3),affine.element(2,4));
    PRINT_MESG("%lf %lf %lf %lf\n", affine.element(3,1), affine.element(3,2), affine.element(3,3),affine.element(3,4));
    PRINT_MESG("%lf %lf %lf %lf\n", affine.element(4,1), affine.element(4,2), affine.element(4,3),affine.element(4,4));
    PRINT_MESG("\n");

    Vector<double> vt(1.0, 1.0, 2.0);
    PRINT_MESG("Vector = %lf %lf %lf\n", vt.x, vt.y, vt.z);
    PRINT_MESG("\n");

    Vector<double> aa = affine.execTrans(vt);
    Vector<double> bb = affine.execMatrixTrans(vt);

    affine.computeComponents();
    Vector<double> xx = affine.execTrans(vt);

    PRINT_MESG("変換\n");
    PRINT_MESG("Comp   aa => %lf %lf %lf\n", aa.x, aa.y, aa.z);
    PRINT_MESG("Comp   xx => %lf %lf %lf\n", xx.x, xx.y, xx.z);
    PRINT_MESG("Matrix bb => %lf %lf %lf\n", bb.x, bb.y, bb.z);
    PRINT_MESG("\n");

    PRINT_MESG("再計算成分\n");
    PRINT_MESG("Scale = %lf %lf %lf\n", affine.getScaleX(), affine.getScaleY(), affine.getScaleZ());
    PRINT_MESG("Shift = %lf %lf %lf\n", affine.getShiftX(), affine.getShiftY(), affine.getShiftZ());
    PRINT_MESG("Rotat = %lf %lf %lf %lf\n", affine.getRotationS(), affine.getRotationX(), affine.getRotationY(), affine.getRotationZ());
    PRINT_MESG("\n");

    AffineTrans<> rev = affine.getInverseAffine();

    PRINT_MESG("逆MATRIX\n");
    PRINT_MESG("%lf %lf %lf %lf\n", rev.element(1,1), rev.element(1,2), rev.element(1,3),rev.element(1,4));
    PRINT_MESG("%lf %lf %lf %lf\n", rev.element(2,1), rev.element(2,2), rev.element(2,3),rev.element(2,4));
    PRINT_MESG("%lf %lf %lf %lf\n", rev.element(3,1), rev.element(3,2), rev.element(3,3),rev.element(3,4));
    PRINT_MESG("%lf %lf %lf %lf\n", rev.element(4,1), rev.element(4,2), rev.element(4,3),rev.element(4,4));
    PRINT_MESG("\n");

    Vector<double> dd = rev.execMatrixTrans(aa);
    Vector<double> cc = rev.execTrans(aa);
    PRINT_MESG("逆変換\n");
    PRINT_MESG("Comp   cc => %lf %lf %lf\n", cc.x, cc.y, cc.z);
    PRINT_MESG("Matrix dd => %lf %lf %lf\n", dd.x, dd.y, dd.z);
    PRINT_MESG("\n");

    PRINT_MESG("再計算成分\n");
    PRINT_MESG("Scale = %lf %lf %lf\n", rev.getScaleX(), rev.getScaleY(), rev.getScaleZ());
    PRINT_MESG("Shift = %lf %lf %lf\n", rev.getShiftX(), rev.getShiftY(), rev.getShiftZ());
    PRINT_MESG("Rotat = %lf %lf %lf %lf\n", rev.getRotationS(), rev.getRotationX(), rev.getRotationY(), rev.getRotationZ());
    PRINT_MESG("\n");

    rev.free();
    affine.free();
    return 0;
}

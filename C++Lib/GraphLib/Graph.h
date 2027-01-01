#ifndef  __JBXL_CPP_MEMORY_SIMPLE_GRAPH_H_
#define  __JBXL_CPP_MEMORY_SIMPLE_GRAPH_H_

/**
@brief    MSGraph の画像に対する図形の描画，塗りつぶし，拡大・縮小・回転，切り出し，複写，特徴抽出，雑音除去のテンプレート関数
@file     Graph.h
@author   Fumi.Iseki (C)

直線，三角形，箱，円，球，円柱，円環の描画は 2D/3D の画像に対応する．
*/

#include "Gdata.h"

// 教材用再帰塗りつぶしの入力サイズ上限．実行スレッドのスタックに合わせてビルド時に指定する．
#ifndef JBXL_PAINT_RECURSIVE_MAX_SIDE
#define JBXL_PAINT_RECURSIVE_MAX_SIDE 1024
#endif

#ifndef JBXL_PAINT3D_RECURSIVE_MAX_SIDE
#define JBXL_PAINT3D_RECURSIVE_MAX_SIDE 512
#endif

#ifndef JBXL_PAINT3D_RECURSIVE_MAX_DEPTH
#define JBXL_PAINT3D_RECURSIVE_MAX_DEPTH 4096
#endif



//
namespace jbxl {


void  rotate_point      (int& x, int& y, double sxc, double syc, double dxc, double dyc, double cst, double snt);
void  rotate_point_angle(int& x, int& y, double sxc, double syc, double dxc, double dyc, double th);

/*
template <typename T> RBound<int>     out_around_MSGraph(MSGraph<T> vp, int x, int y, int mode=8);
template <typename T> Vector<double>  dgree_circle_MSGraph(MSGraph<T> vp);
template <typename T> double          count_around_MSGraph(MSGraph<T> vp);
template <typename T> int             count_area_MSGraph(MSGraph<T> xp);
template <typename T> int             count_object_MSGraph(MSGraph<T> xp, int mn, int mx);
template <typename T> RBound<int>     get_boundary_MSGraph(MSGraph<T> vp, int mn, int mx);

template <typename T, typename R> void  cat_MSGraph (MSGraph<R>  src, MSGraph<T>& dst);
template <typename T, typename R> void  cat_MSGraph (MSGraph<R>* src, MSGraph<T>* dst);
template <typename T, typename R> void  copy_MSGraph(MSGraph<R>  src, MSGraph<T>& dst);
template <typename T, typename R> void  copy_MSGraph(MSGraph<R>* src, MSGraph<T>* dst);
template <typename T> MSGraph<T>        dup_MSGraph(MSGraph<T>  src);
template <typename T> MSGraph<T>*       dup_MSGraph(MSGraph<T>* src);

template <typename T> void              ToPola(Vector<T> nv, double& cst, double& snt, double& csf, double& snf, double pcsf=0.0, double psnf=1.0)
template <typename T, typename R> void  Local2World(MSGraph<T> gd, MSGraph<T> vp, Vector<R> oq, Vector<R> op, Vector<R> ex);

template <typename T> void  MSGraph_chngColor(MSGraph<T> vp, int f, int t);
template <typename T> int   MSGraph_Paint    (MSGraph<T> vp, int x, int y, int mn, int mx, int cc, int mode=8);
template <typename T> int   MSGraph_Paint3D  (MSGraph<T> vp, int x, int y, int z, int mn, int mx, int cc, int mode=8);
template <typename T> void  MSGraph_Line     (MSGraph<T> vp, int x1, int y1, int x2, int y2, int cc);
template <typename T> void  MSGraph_Line3D   (MSGraph<T> vp, int x1, int y1, int z1, int x2, int y2, int z2, int cc);
template <typename T> int   MSGraph_Triangle (MSGraph<T> vp, int x1, int y1, int x2, int y2, int x3, int y3, int cc, int mode=OFF);
template <typename T> int   MSGraph_Box      (MSGraph<T> vp, int x1, int y1, int x2, int y2, int cc, int mode=OFF);
template <typename T> int   MSGraph_Circle   (MSGraph<T> vp, int x, int y, int r, int cc, int mode=OFF);
template <typename T> int   MSGraph_Circle3D (MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int cc, int mode=OFF);
template <typename T> int   MSGraph_Pool     (MSGraph<T> vp, Vector<> a, Vector<> b, int rr, int cc);
template <typename T> int   MSGraph_Torus    (MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int ra, int cc);
template <typename T> void  MSGraph_Sphere   (MSGraph<T> vp, Vector<> a, int r, int cc, int mode=1);

template <typename T> MSGraph<T> cut_object_MSGraph(MSGraph<T> vp, int mn, int mx, int blank=BOUNDARY_BLANK, bool ecnt=false);
template <typename T> MSGraph<T> cut_object_MSGraph(MSGraph<T> vp, int mn, int mx, RBound<int> rbound, int blank=BOUNDARY_BLANK, bool ecnt=false);
template <typename T> MSGraph<T> cut_object_MSGraph(MSGraph<T> vp, RBound<int> rbound, bool ecnt=false);

template <typename T> MSGraph<T> zoom_MSGraph  (MSGraph<T> vp, double zm, int mode=ON);
template <typename T> MSGraph<T> reduce_MSGraph(MSGraph<T> vp, double rc, int mode=ON)
template <typename T> MSGraph<T> rotate_MSGraph(MSGraph<T> vp, int xs, int ys, double cst, double snt, int mode=ON);
template <typename T> MSGraph<T> rotate_MSGraph(MSGraph<T> vp, double th, int mode=ON);

template <typename T> MSGraph<T>  x_reverse_MSGraph(MSGraph<T> vp);
template <typename T> MSGraph<T>  grab_MSGraph(MSGraph<T>  vp, int x1, int y1, int x2, int y2);
template <typename T> MSGraph<T>* grab_MSGraph(MSGraph<T>* vp, int x1, int y1, int x2, int y2);
template <typename T> void  set_around_MSGraph(MSGraph<T> vp, int cc);

template <typename T> int         addPaint_MSGraph(MSGraph<T> xp, int x, int y, int mn, int mx, int add, int mode=8);
template <typename T> MSGraph<T>  Density_Filter(MSGraph<T> vp, int size, double rate, int mode=8, int work_color=0);
template <typename T> MSGraph<T>  Density_Mask(MSGraph<T> vp, double rate, int mode=8, int work_color=0);
template <typename T> void        delete_noise_MSGraph(MSGraph<T> vp, int size, int mode=8, int work_color=0)
*/


/**
<code>template &lt;typename T&gt;  Vector&lt;double&gt;  dgree_circle_MSGraph(MSGraph&lt;T&gt; vp)</code>

2D画像において，vp.zero以外の輝度値のオブジェクトの分散度（円形度の逆数）を計算する．@n
穴空きのオブジェクトも計算可能．独自アルゴリズム．

@param   vp        画像データ

@retval  Vector.x  外周
@retval  Vector.y  面積
@retval  Vector.z  分散度．オブジェクトが無い場合は -1.0
@retval  x, y, z が全て -1.0  画像が無い，または作業領域を確保できない．
*/
template <typename T>  Vector<double>  dgree_circle_MSGraph(MSGraph<T> vp)
{
    Vector<double> vt;
    double fac = 1.113757;
//  double fac = 1.182;

    vt.z  = -1.0;
    vt.x  = count_around_MSGraph(vp);
    if (vt.x<0.0) {
        vt.y = -1.0;
        return vt;
    }
    vt.y  = count_area_MSGraph(vp);
    if (vt.y!=0) vt.z = (vt.x*vt.x)/(4.*PI*vt.y)/fac;

    return vt;
}


/**
<code>template &lt;typename T&gt;  Vector&lt;double&gt;  object_feature_MSGraph(MSGraph&lt;T&gt; vp, int mn, int mx)</code>

2D画像において，mn〜mxの輝度値のオブジェクトの分散度（円形度の逆数）を計算する．@n
穴空きのオブジェクトも計算可能．独自アルゴリズム．

@param   vp  画像データ
@param   mn  輝度値の最小
@param   mx  輝度値の最大

@retval  Vector<double>.x  領域の個数
@retval  Vector<double>.y  全面積
@retval  Vector<double>.z  分散度
@retval  x, y, z が全て -1.0  作業領域を確保できない (塗りつぶしの失敗を含む)．
*/
template <typename T>  Vector<double>  object_feature_MSGraph(MSGraph<T> vp, int mn, int mx)
{
    int  cnt = 0;
    int  nx, ny;
    MSGraph<T> pp;
    Vector<double> vt;
    Vector<double> err(-1.0, -1.0, -1.0);

    if (vp.gp==NULL) return err;
    pp.mimicry(vp);
    if (pp.gp==NULL) return err;
    for (int i=0; i<pp.xs*pp.ys*pp.zs; i++) pp.gp[i] = vp.gp[i];

    // 塗りつぶしに失敗した場合 (負の戻り値) は，結果が不正になるので中止する
    bool ok = MSGraph_Paint(pp, 0, 0, pp.zero, pp.zero, mx+1, 4)>=0;

    for (int j=0; j<pp.ys && ok; j++) {
        ny = pp.xs*j;
        for (int i=0; i<pp.xs && ok; i++) {
            nx = ny + i;
            if (pp.gp[nx]==pp.zero) {
                ok = MSGraph_Paint(pp, i, j, pp.zero, pp.zero, mx, 8)>=0;
            }
        }
    }

    if (ok) ok = MSGraph_Paint(pp, 0, 0, mx+1, mx+1, pp.zero, 4)>=0;
    if (!ok) {
        pp.free();
        return err;
    }

    vt = dgree_circle_MSGraph<T>(pp);
    if (vt.x<0.0) {
        pp.free();
        return err;
    }

    for (int j=0; j<pp.ys && ok; j++) {
        ny = pp.xs*j;
        for (int i=0; i<pp.xs && ok; i++) {
            nx = ny + i;
            if (pp.gp[nx]>=mn && pp.gp[nx]<=mx) {
                 ok = MSGraph_Paint(pp, i, j, mn, mx, pp.zero, 8)>=0;
                 cnt++;
            }
        }
    }
    pp.free();
    if (!ok) return err;
    vt.x = (double)cnt;

    return vt;
}


/**
<code>template &lt;typename T&gt;  double  count_around_MSGraph(MSGraph&lt;T&gt; vp)</code>

2D画像において，vp.zero以外の輝度値のオブジェクトの周囲長を測る．@n
穴空きのオブジェクトも計算可能．独自アルゴリズム(C) 2002 

面積が 4以下では不正確になる．@n
画像の外は vp.zero とみなすので，画像の縁に接するオブジェクトも計算できる．

@param  vp  対象の画像．変更しない
@return 周囲長．画像が無い場合と作業領域を確保できない場合は -1.0
*/
template <typename T>  double  count_around_MSGraph(MSGraph<T> vp)
{
    int  i, j, m, n, cc;
    bool    sflg;
    double  cnt;
    const double qs = 0.70710678118654752440084436210;  // sqrt(2.)/2.
    MSGraph<T> xp, pp;

    if (vp.gp==NULL || vp.xs<=0 || vp.ys<=0 || vp.xs>INT_MAX-2 || vp.ys>INT_MAX-2) return -1.0;

    // 縁に接するオブジェクトのために，周りに 1画素の余白を付ける
    pp.set(vp.xs+2, vp.ys+2, 1, vp.zero);
    if (pp.isNull()) return -1.0;
    for (j=0; j<vp.ys; j++) {
        for (i=0; i<vp.xs; i++) {
            pp.gp[(j+1)*pp.xs+i+1] = vp.gp[j*vp.xs+i];
        }
    }

    xp = zoom_MSGraph(pp, 2, OFF);
    pp.free();
    if (xp.isNull()) return -1.0;

    cnt = 0.0;
    for (j=1; j<xp.ys-1; j+=2) {
        for (i=1; i<xp.xs-1; i+=2) {
            cc = 0;
            sflg = false;
            for (n=0; n<2; n++) { 
                for (m=0; m<2; m++) {
                    if (xp.point(i+m, j+n)!=vp.zero) {
                        cc++;
                        if (n>0) if (xp.point(i+(1-m), j)!=vp.zero) sflg = true;    // 対角チェック
                    }
                }
            }

            if (cc==1 || cc==3)  cnt += qs;
            else if (cc==2) { 
                if (sflg==false) cnt += 1;
                else             cnt += 2;
            }
        }
    }
    xp.free();

    return cnt;
}


/**
<code>template &lt;typename T&gt;  int  count_area_MSGraph(MSGraph&lt;T&gt; xp)</code>

面積を測る．

@param  xp  対象の画像．3D の場合は体積になる
@return 輝度値が xp.zero でない画素の数
*/
template <typename T>  int  count_area_MSGraph(MSGraph<T> xp)
{
    int ss = 0;

    for (int i=0; i<xp.xs*xp.ys*xp.zs; i++) {
        if (xp.gp[i]!=xp.zero) ss++;
    }
    return ss;
}


/**
<code>template &lt;typename T&gt;  int  count_object_MSGraph(MSGraph&lt;T&gt; xp, int mn, int mx)</code>

2D画像において，mn〜mxの輝度値のオブジェクトの数を数える．

@param  xp  対象の画像．変更しない
@param  mn  対象とする輝度値の最小値
@param  mx  対象とする輝度値の最大値
@return オブジェクトの数
@retval JBXL_GRAPH_NODATA_ERROR  xp.gp が NULL．
@retval JBXL_GRAPH_MEMORY_ERROR  作業領域を確保できない (塗りつぶしの失敗を含む)．
*/
template <typename T>  int  count_object_MSGraph(MSGraph<T> xp, int mn, int mx)
{
    int  cnt = 0;
    int  nx, ny;
    MSGraph<T> pp;

    if (xp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    pp.mimicry(xp);
    if (pp.gp==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    for (int i=0; i<pp.xs*pp.ys*pp.zs; i++) pp.gp[i] = xp.gp[i];

    // 塗りつぶしに失敗した場合 (負の戻り値) は，数が不正になるので中止する
    bool ok = MSGraph_Paint(pp, 0, 0, pp.zero, pp.zero, mx+1, 4)>=0;

    for (int j=0; j<pp.ys && ok; j++) {
        ny = pp.xs*j;
        for (int i=0; i<pp.xs && ok; i++) {
            nx = ny + i;
            if (pp.gp[nx]==pp.zero) {
                ok = MSGraph_Paint(pp, i, j, pp.zero, pp.zero, mx, 8)>=0;
            }
        }
    }

    if (ok) ok = MSGraph_Paint(pp, 0, 0, mx+1, mx+1, pp.zero, 4)>=0;

    for (int j=0; j<pp.ys && ok; j++) {
        ny = pp.xs*j;
        for (int i=0; i<pp.xs && ok; i++) {
            nx = ny + i;
            if (pp.gp[nx]>=mn && pp.gp[nx]<=mx) {
                 ok = MSGraph_Paint(pp, i, j, mn, mx, pp.zero, 8)>=0;
                 cnt++;
            }
        }
    }
    pp.free();

    if (!ok) return JBXL_GRAPH_MEMORY_ERROR;
    return cnt;
}


/**
<code>template &lt;typename T&gt;  RBound&lt;int&gt;  out_around_MSGraph(MSGraph&lt;T&gt; vp, int x, int y, int mode=8)</code>

2Dグラフィックデータ構造体 vpの(x,y)にあるオブジェクトの周囲長を得る．

@param  vp    操作対象となる 2D グラフィックデータ構造体．
@param  x, y  情報を得たいオブジェクト内の左上縁（境界）の座標．@n
    　        または，左上方向のオブジェクト外の座標（この場合，上記の座標を探す）@n
              この座標の左横に情報を得たいオブジェクトの一部が在ってはいけない．
@param mode   モード．@b 4: 4近傍探索．@b その他:8近傍探索．

@return 境界構造体rb   
@retval rb.xmax オブジェクトの x座標の最大値．
@retval rb.xmin オブジェクトの x座標の最小値．
@retval rb.ymax オブジェクトの y座標の最大値．
@retval rb.ymin オブジェクトの y座標の最小値．
@retval rb.zmax 8近傍モード時の斜めの距離の回数．
@retval rb.zmin オブジェクトの周囲長．ただし，8近傍モードの場合，斜めの距離も1と数える．@n
                周囲長を rb.zmin + rb.zmax*{sqrt(2.)-1} で計算する場合もある．
@retval rb.zmin<0 エラー．@n
                JBXL_GRAPH_IVDARG_ERROR: vp.gp が NULL，または画像サイズが不正．@n
                JBXL_GRAPH_IVDPARAM_ERROR: (x,y) から右下にオブジェクトが無い．@n
                JBXL_GRAPH_ERROR: 輪郭の追跡が終わらない (開始点の条件を満たしていない)．
@attention
1ドットの長さは 1と数える．画像の外は背景として扱う．
*/  
template <typename T>  RBound<int>  out_around_MSGraph(MSGraph<T> vp, int x, int y, int mode=8)
{
    int   i, j, sp, cp, w, ll, ss;
    int   xx, yy, vx, vy, ix;
    bool  eflg=false;

    int   r8[8]={-1, 1, -1, -1, 1, -1, 1, 1};
    int   r4[8]={ 0, 1, -1,  0, 0, -1, 1, 0};
    int*  cc;

    RBound<int>  rb;
    if (vp.gp==NULL || vp.xs<=0 || vp.ys<=0 || vp.xs>INT_MAX/vp.ys) {
        rb.zmin = JBXL_GRAPH_IVDARG_ERROR;
        return rb;
    }
    if (x<0) x = 0;
    if (y<0) y = 0;

    // オブジェクトを探す
    for (j=y; j<vp.ys && !eflg; j++) { 
        for (i=x; i<vp.xs; i++) {
            if (vp.gp[i+j*vp.xs]!=vp.zero) {
                x = i;
                y = j;
                eflg = true;
                break;
            }
        }
    }
    if (!eflg) {
        rb.zmin = JBXL_GRAPH_IVDPARAM_ERROR;
        return rb;
    }
    eflg = false;

    rb.set(x, x, y, y);
    i = y*vp.xs + x;

    sp = cp = i;
    ss = ll = 0;
    vx = 1;
    vy = 0;

    if (mode==4) {
        ix = 4;
        cc = r4;
    }
    else {
        ix = 8;
        cc = r8;
    }

    // 輪郭の長さは 4*画素数 を越えない
    long long limit = 4LL*vp.xs*vp.ys + 4;

    do {
        w  = abs(vx)+abs(vy);
        xx = (vx*cc[0]+vy*cc[1])/w;
        yy = (vx*cc[2]+vy*cc[3])/w;
        for (j=1; j<=ix; j++) {
            // 画像の外は背景として扱う
            int nx = cp%vp.xs + xx;
            int ny = cp/vp.xs + yy;
            if (nx>=0 && nx<vp.xs && ny>=0 && ny<vp.ys && vp.gp[ny*vp.xs+nx]!=vp.zero) {
                vx = xx;
                vy = yy;
                cp = ny*vp.xs + nx;
                rb.xmax = Max(rb.xmax, nx);
                rb.ymax = Max(rb.ymax, ny);
                rb.xmin = Min(rb.xmin, nx);
                rb.ymin = Min(rb.ymin, ny);
                break;
            }
            else {
                if(sp==cp && xx==-1 && yy==0) {
                    eflg = true;
                    break;
                }
                w  = abs(xx)+abs(yy);
                vx = (xx*cc[4]+yy*cc[5])/w;
                vy = (xx*cc[6]+yy*cc[7])/w;
                xx = vx;
                yy = vy;
            }
        }
        ll++;
        if (abs(vx)+abs(vy)==2) ss++;
        if (ll>limit) {
            rb.zmin = JBXL_GRAPH_ERROR;
            return rb;
        }
    } while(!eflg);

    if (mode==4) ss = 0;
    (rb.xmax)++;
    (rb.ymax)++;
    (rb.xmin)--;
    (rb.ymin)--;
    rb.zmax = ss;
    rb.zmin = ll;
    return  rb;
}


/**
<code>template &lt;typename T&gt;  RBound&lt;int&gt;  get_boundary_MSGraph(MSGraph&lt;T&gt; vp, T mn, T mx)</code>

3Dオブジェクト境界を得る．

@param  vp  対象の画像．変更しない
@param  mn  対象とする輝度値の最小値
@param  mx  対象とする輝度値の最大値
@return 輝度値が mn～mx の画素を全て含む境界．画像の rbound の範囲に切り詰める
*/
template <typename T>  RBound<int>  get_boundary_MSGraph(MSGraph<T> vp, T mn, T mx)
{
    int  nx, ny, nz, ps;
    RBound<int> rb;

    rb.set(vp.xs, 0, vp.ys, 0, vp.zs, 0);

    ps = vp.xs*vp.ys;
    for (int k=0; k<vp.zs; k++) {
        nz = k*ps;
        for (int j=0; j<vp.ys; j++) {
            ny = j*vp.xs + nz;
            for (int i=0; i<vp.xs; i++) {
                nx = i + ny;
                if (vp.gp[nx]>=mn && vp.gp[nx]<=mx) {
                    rb.fusion((T)i, (T)j, (T)k);
                }
            }
        }
    }
    rb.cutdown(vp.rbound);

    return rb;
}


/**
<code>template &lt;typename T, typename R&gt;  void  cat_MSGraph(MSGraph&lt;R&gt; src, MSGraph&lt;T&gt;&amp; dst)</code>

MSGraph<R>型データのバッファ部を MSGraph<T>型のバッファ部へ上書き（追加）する．@n
位置，サイズは自動調整される．

@param  src  コピー元グラフィックデータ
@param  dst  コピー先グラフィックデータ
*/
template <typename T, typename R>  void  cat_MSGraph(MSGraph<R> src, MSGraph<T>& dst)
{
    if ((void*)src.gp==(void*)dst.gp) return;

    int  i, x, y, z;
    MSGraph<T>   vp;
    RBound<int>  rb;

    rb.xmin = Min(src.rbound.xmin, dst.rbound.xmin);
    rb.ymin = Min(src.rbound.ymin, dst.rbound.ymin);
    rb.zmin = Min(src.rbound.zmin, dst.rbound.zmin);
    rb.xmax = Max(src.rbound.xmax, dst.rbound.xmax);
    rb.ymax = Max(src.rbound.ymax, dst.rbound.ymax);
    rb.zmax = Max(src.rbound.zmax, dst.rbound.zmax);

    vp.set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, dst.zero, dst.base, dst.RZxy);
    if (vp.gp==NULL) return;
    vp.rbound = rb;
    vp.max = Max((T)src.max, dst.max); 
    vp.min = Min((T)src.min, dst.min); 

    for (i=0; i<dst.xs*dst.ys*dst.zs; i++) {
        if (dst.gp[i]!=dst.zero) {
            x = i%dst.xs          + dst.rbound.xmin - rb.xmin;
            y = (i/dst.xs)%dst.ys + dst.rbound.ymin - rb.ymin;
            z = i/(dst.xs*dst.ys) + dst.rbound.zmin - rb.zmin;
            vp.gp[z*vp.xs*vp.ys + y*vp.xs + x] = dst.gp[i];
        }
    }

    for (i=0; i<src.xs*src.ys*src.zs; i++) {
        if (src.gp[i]!=src.zero) {
            x = i%src.xs          + src.rbound.xmin - rb.xmin;
            y = (i/src.xs)%src.ys + src.rbound.ymin - rb.ymin;
            z = i/(src.xs*src.ys) + src.rbound.zmin - rb.zmin;
            vp.gp[z*vp.xs*vp.ys + y*vp.xs + x] = (T)src.gp[i];
        }
    }

    dst.free();
    dst = vp;
    return;
}


/**
<code>template &lt;typename T, typename R&gt;  void  cat_MSGraph(MSGraph&lt;R&gt;* src, MSGraph&lt;T&gt;* dst)</code>

MSGraph<R>型データのバッファ部を MSGraph<T>型のバッファ部へ上書き（追加）する．@n
位置，サイズは自動調整される．

@param  src  コピー元グラフィックデータ
@param  dst  コピー先グラフィックデータ
*/
template <typename T, typename R>  void  cat_MSGraph(MSGraph<R>* src, MSGraph<T>* dst)
{
    if (src==NULL || dst==NULL) return;
    if ((void*)src->gp==(void*)dst->gp) return;

    int  i, x, y, z;
    MSGraph<T>   vp;
    RBound<int>  rb;

    rb.xmin = Min(src->rbound.xmin, dst->rbound.xmin);
    rb.ymin = Min(src->rbound.ymin, dst->rbound.ymin);
    rb.zmin = Min(src->rbound.zmin, dst->rbound.zmin);
    rb.xmax = Max(src->rbound.xmax, dst->rbound.xmax);
    rb.ymax = Max(src->rbound.ymax, dst->rbound.ymax);
    rb.zmax = Max(src->rbound.zmax, dst->rbound.zmax);

    vp.set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, dst->zero, dst->base, dst->RZxy);
    if (vp.gp==NULL) return;
    vp.rbound = rb;
    vp.max = Max((T)src->max, dst->max); 
    vp.min = Min((T)src->min, dst->min); 

    for (i=0; i<dst->xs*dst->ys*dst->zs; i++) {
        if (dst->gp[i]!=dst->zero) {
            x = i%dst->xs           + dst->rbound.xmin - rb.xmin;
            y = (i/dst->xs)%dst->ys + dst->rbound.ymin - rb.ymin;
            z = i/(dst->xs*dst->ys) + dst->rbound.zmin - rb.zmin;
            vp.gp[z*vp.xs*vp.ys + y*vp.xs + x] = dst->gp[i];
        }
    }

    for (i=0; i<src->xs*src->ys*src->zs; i++) {
        if (src->gp[i]!=src->zero) {
            x = i%src->xs           + src->rbound.xmin - rb.xmin;
            y = (i/src->xs)%src->ys + src->rbound.ymin - rb.ymin;
            z = i/(src->xs*src->ys) + src->rbound.zmin - rb.zmin;
            vp.gp[z*vp.xs*vp.ys + y*vp.xs + x] = (T)src->gp[i];
        }
    }

    dst->free();
    *dst = vp;
    return;
}


/**
<code>template &lt;typename R, typename T&gt;  void  copy_MSGraph(MSGraph&lt;R&gt; src, MSGraph&lt;T&gt;&amp; dst)</code>

MSGraph<R>型データのバッファ部を MSGraph<T>型のバッファ部へコピーする．@n
dstのデータ部がある場合は破棄される．

@param  src  コピー元グラフィックデータ
@param  dst  コピー先グラフィックデータ
*/
template <typename R, typename T>  void  copy_MSGraph(MSGraph<R> src, MSGraph<T>& dst)
{
    if ((void*)src.gp==(void*)dst.gp) return;

    MSGraph<T> vp;
    
    vp.getm(src.xs, src.ys, src.zs, (T)src.zero);
    if (vp.gp==NULL) {
        dst.free();
        dst.gp = NULL;
        dst.state = JBXL_GRAPH_MEMORY_ERROR;
        return;
    }

    vp.max   = (T)src.max;
    vp.min   = (T)src.min;
    vp.base  = (T)src.base;
    vp.color = src.color;
    vp.state = src.state;
    for (int i=0; i<vp.xs*vp.ys*vp.zs; i++) vp.gp[i] = (T)src.gp[i];
    
    dst.free();
    dst = vp;
    return;
}


/**
<code>template &lt;typename R, typename T&gt;  void  copy_MSGraph(MSGraph&lt;R&gt;* src, MSGraph&lt;T&gt;* dst)</code>

MSGraph<R>型データのバッファ部を MSGraph<T>型のバッファ部へコピーする．@n
dstのデータ部がある場合は破棄される．

@param  src  コピー元グラフィックデータ
@param  dst  コピー先グラフィックデータ
*/
template <typename R, typename T>  void  copy_MSGraph(MSGraph<R>* src, MSGraph<T>* dst)
{
    if (src==NULL || dst==NULL) return;
    if ((void*)src->gp==(void*)dst->gp) return;

    MSGraph<T> vp;
    
    vp.getm(src->xs, src->ys, src->zs, (T)src->zero);
    if (vp.gp==NULL) {
        dst->free();
        dst->gp = NULL;
        dst->state = JBXL_GRAPH_MEMORY_ERROR;
        return;
    }

    vp.max   = (T)src->max;
    vp.min   = (T)src->min;
    vp.base  = (T)src->base;
    vp.color = src->color;
    vp.state = src->state;
    for (int i=0; i<vp.xs*vp.ys*vp.zs; i++) vp.gp[i] = (T)src->gp[i];
    
    dst->free();
    *dst = vp;
    return;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  dup_MSGraph(MSGraph&lt;R&gt; src)</code>

MSGraph<T>型データのコピーを作成する．

@param  src  コピー元グラフィックデータ
@return コピーされた MSGraph<T>型のデータ
*/
template <typename T>  MSGraph<T>  dup_MSGraph(MSGraph<T> src)
{
    MSGraph<T> vp;

    vp.init();
    if (src.isNull()) {
        vp.state = JBXL_GRAPH_NODATA_ERROR;
        return vp;
    }
    
    vp = src;
    vp.getm(src.xs, src.ys, src.zs, src.zero);
    if (vp.gp==NULL) {
        vp.init();
        vp.state = JBXL_GRAPH_MEMORY_ERROR;
        return vp;
    }

    for (int i=0; i<vp.xs*vp.ys*vp.zs; i++) vp.gp[i] = src.gp[i];
    
    return vp;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;*  dup_MSGraph(MSGraph&lt;T&gt;* src)</code>

MSGraph<T>型データのコピーを作成する．

@param  src  コピー元グラフィックデータ
@return コピーされた MSGraph<T>型のデータ
*/
template <typename T>  MSGraph<T>*  dup_MSGraph(MSGraph<T>* src)
{
    if (src==NULL) return NULL;
    MSGraph<T>* vp = new MSGraph<T>();

    vp->init();
    if (src->isNull()) {
        vp->state = JBXL_GRAPH_NODATA_ERROR;
        return vp;
    }
    
    *vp = *src;
    vp->getm(src->xs, src->ys, src->zs, src->zero);
    if (vp->gp==NULL) {
        vp->init();
        vp->state = JBXL_GRAPH_MEMORY_ERROR;
        return vp;
    }

    for (int i=0; i<vp->xs*vp->ys*vp->zs; i++) vp->gp[i] = src->gp[i];
    
    return vp;
}


/**
<code>template &lt;typename T&gt;  void  ToPola(Vector&lt;T&gt; nv, double&amp; cst, double&amp; snt, double&amp; csf, double&amp; snf, double pcsf=0.0, double psnf=1.0)</code>

ベクトル nvの単位ベクトルを極座標 (1,θ,φ) へ変換する．

ただし，θφは sin, cosの値として返される．．ベクトル nvのノルムは計算されている必要がある．

@param[in]   nv   方向ベクトル．
@param[out]  cst  指定しない．cosθの値が入る．
@param[out]  snt  指定しない．sinθの値が入る．
@param[out]  csf  通常は cosφの値が入る．sinθ≒0 の場合は pcsfの値が代入される．
@param[out]  snf  通常は sinφの値が入る．sinθ≒0 の場合は psnfの値が代入される．
@param[in]   pcsf sinθ≒0 の場合に csfに代入される．連続計算の場合に直前の cosφの値を指定する．
@param[in]   psnf sinθ≒0 の場合に snfに代入される．連続計算の場合に直前の sinφの値を指定する．
*/
template <typename T>  void  ToPola(Vector<T> nv, double& cst, double& snt, double& csf, double& snf, double pcsf=0.0, double psnf=1.0)
{
    if (nv.n!=1.0) nv.normalize();
    if (nv.z<-1.0) nv.z = -1.0;
    if (nv.z> 1.0) nv.z =  1.0;
    cst = nv.z;
    snt = sqrt(1.0-nv.z*nv.z);

    if (snt<Sin_Tolerance) {
        cst = Sign(cst);
        snt = 0.0;
        csf = pcsf;
        snf = psnf;
    }
    else {
        csf = nv.x/snt;
        snf = nv.y/snt;
    }
/*  
    if (*snt<Sin_Tolerance) {
        *cst = Sign(*cst);
        *snt = 0.0;
    }

    double rr = sqrt(nv.x*nv.x + nv.y*nv.y);
    if (rr<=Zero_Eps) {
        *csf = 0.0;
        *snf = 1.0;
    }
    else {
        *csf = nv.x/rr;
        *snf = nv.y/rr;
    }
*/  
    return;
}


/**
<code>template &lt;typename T, typename R&gt;</code>
void  Local2World(MSGraph<T> gd, MSGraph<T> vp, Vector<R> oq, Vector<R> op, Vector<R> ex, double pcsf=0.0, double psnf=1.0)

ローカルな観測座標系のグラフィック vpをグローバル座標系のグラフィック gd に埋めこむ．

ローカルな観測座標系　→　ローカルな極座標系　→　グローバル座標系@n
変換先の点の周りの格子点全てに値を設定する．

@param  gd    グローバル座標系のグラフィック空間．
@param  vp    観測座標系のグラフィックデータ（左上が原点）．
@param  oq    グローバル座標系から見たローカルな極座標系の原点の座標．
@param  op    観測座標系から見たローカルな極座標系の原点の座標．
@param  ex    ローカルな極座標系から見た観測座標系のx軸（ローカルな極座標系でのz軸）の向き．
@param  pcsf  sinθ≒0 の場合に *csfに代入される．連続計算の場合に直前の cosφの値を指定する．
@param  psnf  sinθ≒0 の場合に *snfに代入される．連続計算の場合に直前の sinφの値を指定する．
*/
template <typename T, typename R>  
    void  Local2World(MSGraph<T> gd, MSGraph<T> vp, Vector<R> oq, Vector<R> op, Vector<R> ex, double* pcsf=NULL, double* psnf=NULL)
{
    int x, y, z, cx, cy, cz;
    double px, py, pz, xx, yy, zz;
    double cst, snt, csf=0.0, snf=1.0;

    if (pcsf!=NULL && psnf!=NULL) {
        csf = *pcsf;
        snf = *psnf;
    }

    ToPola(ex, cst, snt, csf, snf, csf, snf);

    for (z=0; z<vp.zs; z++) {
        cz = z*vp.xs*vp.ys;
        for (y=0; y<vp.ys; y++) {
            cy = cz + y*vp.xs;
            for (x=0; x<vp.xs; x++) {
                cx = cy + x;
                if (vp.gp[cx]!=vp.zero) {
                    px = z - op.z;  // ローカルな極座標系の原点へ
                    py = op.x - x;
                    pz = op.y - y;
                    xx = px*snt*csf - py*snf - pz*cst*csf + oq.x;
                    yy = px*snt*snf + py*csf - pz*cst*snf + oq.y;
                    zz = px*cst           + pz*snt   + oq.z;
                    gd.set_vPoint(xx, yy, zz, vp.gp[cx], ON);
                }
            }
        }
    }

    if (pcsf!=NULL && psnf!=NULL) {
        *pcsf = csf;
        *psnf = snf;
    }
}


/**
輝度値が f の画素を全て t に変える．

@param  vp  対象の画像．内容を直接書き換える
@param  f   変更前の輝度値
@param  t   変更後の輝度値
*/
template <typename T>  void  MSGraph_changeColor(MSGraph<T> vp, int f, int t)
{
    for (int i=0; i<vp.xs*vp.ys*vp.zs; i++) {
        if (vp.gp[i]==(T)f) vp.gp[i] = (T)t;
    }
}


/// 塗りつぶし用の作業スタック (区間 l〜r, 行 y, スライス z)
struct _MSGraphPaintSpan {
    int  l, r, y, z;
};

struct _MSGraphPaintStack {
    _MSGraphPaintSpan* span;
    size_t  num;
    size_t  size;
};


inline bool  _MSGraph_paint_push(_MSGraphPaintStack* st, int l, int r, int y, int z)
{
    if (st->num==st->size) {
        size_t size = st->size==0 ? 256 : st->size*2;
        if (size>SIZE_MAX/sizeof(_MSGraphPaintSpan)) return false;
        _MSGraphPaintSpan* span = (_MSGraphPaintSpan*)realloc(st->span, size*sizeof(_MSGraphPaintSpan));
        if (span==NULL) return false;
        st->span = span;
        st->size = size;
    }
    st->span[st->num].l = l;
    st->span[st->num].r = r;
    st->span[st->num].y = y;
    st->span[st->num].z = z;
    st->num++;
    return true;
}


/// 画素 idx が塗る対象 (mn〜mx の範囲内で，まだ印が無い) か．比較は従来と同じく T に変換して行う．
template <typename T>  inline bool  _MSGraph_paint_target(const T* gp, const uByte* mark, size_t idx, T mn, T mx)
{
    return !(gp[idx]>mx || gp[idx]<mn) && !(mark[idx>>3] & (1<<(idx&7)));
}


/**
<code>template &lt;typename T&gt;  int  _MSGraph_paint_region(MSGraph&lt;T&gt; vp, int x, int y, int z, int zs, int mn, int mx, int cc, bool conn8)</code>

vp の (x,y,z) から始めて，mn〜mx の画素を cc で塗る．zs 枚のスライス (0〜zs-1) を対象とする．
スライス内は 4近傍 (conn8 なら 8近傍)，スライス間は z方向に隣接する画素をつなぐ．
再帰を使わず走査線単位に処理する．まず塗る区間を全て求めてから塗るので，作業領域が確保できない場合は
画像を変更せずに JBXL_GRAPH_MEMORY_ERROR を返す．成功した場合は塗った画素数を返す．
*/
template <typename T>  int  _MSGraph_paint_region(MSGraph<T> vp, int x, int y, int z, int zs, int mn, int mx, int cc, bool conn8)
{
    _MSGraphPaintStack st   = {NULL, 0, 0};     // 調べる区間の候補
    _MSGraphPaintStack done = {NULL, 0, 0};     // 塗る区間
    int    xs = vp.xs, ys = vp.ys;
    size_t ps = (size_t)vp.xs*vp.ys;
    T      tmn = (T)mn, tmx = (T)mx;

    if (ps>(SIZE_MAX-7)/(size_t)zs) return JBXL_GRAPH_MEMORY_ERROR;
    uByte* mark = (uByte*)calloc(1, (ps*zs+7)/8);      // 塗る画素の印
    if (mark==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    long long count = 0;
    bool ok = _MSGraph_paint_push(&st, x, x, y, z);
    while (ok && st.num>0) {
        _MSGraphPaintSpan sp = st.span[--st.num];
        size_t base = (size_t)sp.z*ps + (size_t)sp.y*xs;
        if (!_MSGraph_paint_target(vp.gp, mark, base+sp.l, tmn, tmx)) continue;

        int l = sp.l, r = sp.l;
        while (l>0    && _MSGraph_paint_target(vp.gp, mark, base+l-1, tmn, tmx)) l--;
        while (r<xs-1 && _MSGraph_paint_target(vp.gp, mark, base+r+1, tmn, tmx)) r++;
        for (int i=l; i<=r; i++) mark[(base+i)>>3] |= (uByte)(1<<((base+i)&7));
        count += r - l + 1;
        ok = _MSGraph_paint_push(&done, l, r, sp.y, sp.z);

        // 上下の行と前後のスライスで，塗る対象となる区間の先頭を積む．
        for (int n=0; n<4 && ok; n++) {
            int ny = sp.y, nz = sp.z, d = 0;
            if      (n==0) { ny = sp.y - 1; d = conn8 ? 1 : 0; }
            else if (n==1) { ny = sp.y + 1; d = conn8 ? 1 : 0; }
            else if (n==2) nz = sp.z - 1;
            else           nz = sp.z + 1;
            if (ny<0 || ny>=ys || nz<0 || nz>=zs) continue;

            size_t nbase = (size_t)nz*ps + (size_t)ny*xs;
            int lo = Max(l-d, 0);
            int hi = Min(r+d, xs-1);
            for (int i=lo; i<=hi && ok; i++) {
                bool in   = _MSGraph_paint_target(vp.gp, mark, nbase+i, tmn, tmx);
                bool prev = i>lo && _MSGraph_paint_target(vp.gp, mark, nbase+i-1, tmn, tmx);
                if (in && !prev) ok = _MSGraph_paint_push(&st, i, i, ny, nz);
            }
        }
    }

    if (ok) {
        for (size_t k=0; k<done.num; k++) {
            T* row = vp.gp + (size_t)done.span[k].z*ps + (size_t)done.span[k].y*xs;
            for (int i=done.span[k].l; i<=done.span[k].r; i++) row[i] = (T)cc;
        }
    }
    ::free(st.span);
    ::free(done.span);
    ::free(mark);

    if (!ok) return JBXL_GRAPH_MEMORY_ERROR;
    if (count>INT_MAX) count = INT_MAX;
    return (int)count;
}


/**
<code>template &lt;typename T&gt;  int  MSGraph_PaintScanline(MSGraph&lt;T&gt; vp, int x, int y, int mn, int mx, int cc, int mode=8)</code>

2Dグラフィックの塗りつぶし．@n
2Dグラフィック vpの点(x,y)から始めて, mn〜mx の輝度値を cc で塗りつぶす．対象は先頭の 2D スライス．@n
再帰を使わない (広い領域でもスタックが溢れない)．

@param  vp    グラフィックデータ構造体．
@param  x     塗りつぶしを始める点の x座標．
@param  y     塗りつぶしを始める点の y座標．
@param  mn    塗りつぶされる輝度値の最小値
@param  mx    塗りつぶされる輝度値の最大値．
@param  cc    塗りつぶしの輝度値．
@param  mode  モード． @b 8, -8：8近傍の塗りつぶし． @b その他：4近傍の塗りつぶし 

@return 塗りつぶした面積（ピクセル数）．cc が mn〜mx の範囲内，(x,y) が範囲外，始点が mn〜mx の範囲外の場合は 0．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_MEMORY_ERROR 作業領域を確保できない．画像は変更されない．
*/
template <typename T>  int  MSGraph_PaintScanline(MSGraph<T> vp, int x, int y, int mn, int mx, int cc, int mode=8)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (cc<=mx && cc>=mn) {
        DEBUG_MODE PRINT_MESG("WARNING: MSGraph_Paint: c = %d. Not be %d< c <%d\n", cc, mn, mx); 
        return 0;
    }
    if (vp.xs<=0 || vp.ys<=0) return 0;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys) return 0;
    if (vp.gp[y*vp.xs+x]>(T)mx || vp.gp[y*vp.xs+x]<(T)mn) return 0;

    return _MSGraph_paint_region(vp, x, y, 0, 1, mn, mx, cc, Xabs(mode)==8);
}


/**
従来の公開関数は走査線方式を使用する．

@param  vp    対象の画像．内容を直接書き換える
@param  x     塗りつぶしを始める点の x座標
@param  y     塗りつぶしを始める点の y座標
@param  mn    塗りつぶされる輝度値の最小値
@param  mx    塗りつぶされる輝度値の最大値
@param  cc    塗りつぶしの輝度値
@param  mode  8 または -8: 8近傍，その他: 4近傍でつなぐ
@return MSGraph_PaintScanline() の戻り値
*/
template <typename T>  int  MSGraph_Paint(MSGraph<T> vp, int x, int y, int mn, int mx, int cc, int mode=8)
{
    return MSGraph_PaintScanline(vp, x, y, mn, mx, cc, mode);
}


template <typename T>  static int  _MSGraph_paint_recursive_visit(const MSGraph<T>& vp, int x, int y,
                                                                  int z, int zs, T mn, T mx, T color, bool conn8, size_t remaining)
{
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys || z<0 || z>=zs) return 0;
    T& pixel = vp.gp[((size_t)z*vp.ys+y)*vp.xs+x];
    if (!(pixel>=mn && pixel<=mx)) return 0;

    if (remaining==0) return JBXL_GRAPH_MEMORY_ERROR;
    pixel = color;
    int count = 1;
    for (int dy=-1; dy<=1; dy++) {
        for (int dx=-1; dx<=1; dx++) {
            if (dx==0 && dy==0) continue;
            if (!conn8 && dx!=0 && dy!=0) continue;
            int n = _MSGraph_paint_recursive_visit(vp, x+dx, y+dy, z, zs, mn, mx, color, conn8, remaining-1);
            if (n<0) return n;
            count += Min(n, INT_MAX-count);
        }
    }
    for (int dz=-1; dz<=1; dz+=2) {
        int n = _MSGraph_paint_recursive_visit(vp, x, y, z+dz, zs, mn, mx, color, conn8, remaining-1);
        if (n<0) return n;
        count += Min(n, INT_MAX-count);
    }
    return count;
}


/**
再帰の学習用に先頭の 2D スライスを塗りつぶす．近傍の指定は MSGraph_PaintScanline() と同じ．
画素ごとに関数を呼ぶため，走査線方式より時間がかかる場合がある．
大きな領域では再帰でスタックを使い切るおそれがあるため，先頭スライスの縦または横が
JBXL_PAINT_RECURSIVE_MAX_SIDE（既定 1024）を超える場合は変更せずに拒否する．
既定の上限内でも，実行するスレッドに十分なスタックを確保すること．

@return 塗りつぶした画素数．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR 画像サイズ，始点，または塗りつぶしの輝度値が無効．
*/
template <typename T>  int  MSGraph_PaintRecursive(MSGraph<T> vp, int x, int y, int mn, int mx, int cc, int mode=8)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (vp.xs<=0 || vp.ys<=0 ||
        vp.xs>JBXL_PAINT_RECURSIVE_MAX_SIDE || vp.ys>JBXL_PAINT_RECURSIVE_MAX_SIDE) return JBXL_GRAPH_IVDARG_ERROR;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys) return JBXL_GRAPH_IVDARG_ERROR;
    T lower = (T)mn, upper = (T)mx, color = (T)cc;
    if (color>=lower && color<=upper) return JBXL_GRAPH_IVDARG_ERROR;

    return _MSGraph_paint_recursive_visit(vp, x, y, 0, 1, lower, upper, color, mode==8 || mode==-8, SIZE_MAX);
}


/**
再帰の学習用に 3D 領域を塗りつぶす．スライス内は 4近傍または 8近傍，
スライス間は同じ (x,y) の画素をつなぐ．走査線方式より時間とスタックを要する場合がある．
各 XY 平面の縦と横はそれぞれ JBXL_PAINT3D_RECURSIVE_MAX_SIDE（既定 512）まで．
Z 方向の寸法には固有の上限を設けない．再帰深さが JBXL_PAINT3D_RECURSIVE_MAX_DEPTH
（既定 4096）を超えると JBXL_GRAPH_MEMORY_ERROR で打ち切る．この場合，塗った部分は残る．
深さの上限内でも実行スレッドに十分なスタックが必要．
@return 塗りつぶしたボクセル数．負の値はエラー．
*/
template <typename T>  int  MSGraph_Paint3DRecursive(MSGraph<T> vp, int x, int y, int z, int mn, int mx, int cc, int mode=8)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    int zs = Max(vp.zs, 1);
    if (vp.xs<=0 || vp.ys<=0 ||
        vp.xs>JBXL_PAINT3D_RECURSIVE_MAX_SIDE || vp.ys>JBXL_PAINT3D_RECURSIVE_MAX_SIDE) return JBXL_GRAPH_IVDARG_ERROR;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys || z<0 || z>=zs) return JBXL_GRAPH_IVDARG_ERROR;
    if ((size_t)vp.xs>SIZE_MAX/sizeof(T)/zs/vp.ys) return JBXL_GRAPH_IVDARG_ERROR;
    T lower = (T)mn, upper = (T)mx, color = (T)cc;
    if (color>=lower && color<=upper) return JBXL_GRAPH_IVDARG_ERROR;

    return _MSGraph_paint_recursive_visit(vp, x, y, z, zs, lower, upper, color, mode==8 || mode==-8,
                                          JBXL_PAINT3D_RECURSIVE_MAX_DEPTH);
}


/**
<code>template &lt;typename T&gt;  int  MSGraph_Paint3DScanline(MSGraph&lt;T&gt; vp, int x, int y, int z, int mn, int mx, int cc, int mode=8)</code>

3Dグラフィックの塗りつぶし．@n
3Dグラフィック vpの点(x,y,z)から始めて, mn〜mx の輝度値を cc で塗りつぶす．@n
スライス内は mode の近傍，スライス間は z方向に隣接する (同じ x,y の) 画素をつなぐ．再帰を使わない．@n
以前の版は各スライスで輝度値が cc の画素を全て z方向の起点にしていたため，塗る前から cc だった画素から
つながっていない領域にも広がることがあった．この版は (x,y,z) からつながった領域だけを塗る．

@param  vp    グラフィックデータ構造体．
@param  x     塗りつぶしを始める点の x座標．
@param  y     塗りつぶしを始める点の y座標．
@param  z     塗りつぶしを始める点の z座標．
@param  mn    塗りつぶされる輝度値の最小値
@param  mx    塗りつぶされる輝度値の最大値．
@param  cc    塗りつぶしの輝度値．
@param  mode  モード．マイナスの場合は塗った範囲 (z) を表示 (DEBUG_MODE)．@n
              @b +-8：平面上で8近傍の塗りつぶし． @b その他：平面上で4近傍の塗りつぶし

@return 塗りつぶした体積（ボクセル数）．cc が mn〜mx の範囲内，(x,y,z) が範囲外，始点が mn〜mx の範囲外の場合は 0．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_MEMORY_ERROR 作業領域を確保できない．画像は変更されない．
*/
template <typename T>  int  MSGraph_Paint3DScanline(MSGraph<T> vp, int x, int y, int z, int mn, int mx, int cc, int mode=8)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (cc<=mx && cc>=mn) {
        DEBUG_MODE PRINT_MESG("WARNING: MSGraph_Paint3D: c = %d. Not be %d< c <%d\n", cc, mn, mx); 
        return 0;
    }
    int zs = Max(vp.zs, 1);
    if (vp.xs<=0 || vp.ys<=0) return 0;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys || z<0 || z>=zs) return 0;
    size_t idx = (size_t)z*vp.xs*vp.ys + (size_t)y*vp.xs + x;
    if (vp.gp[idx]>(T)mx || vp.gp[idx]<(T)mn) return 0;

    int ss = _MSGraph_paint_region(vp, x, y, z, zs, mn, mx, cc, Xabs(mode)==8);
    if (mode<0) {
        DEBUG_MODE PRINT_MESG("MSGraph_Paint3D: start z = %d, painted = %d\n", z, ss);
    }
    return ss;
}


/**
従来の公開関数は走査線方式を使用する．

@param  vp    対象の画像．内容を直接書き換える
@param  x     塗りつぶしを始める点の x座標
@param  y     塗りつぶしを始める点の y座標
@param  z     塗りつぶしを始める点の z座標
@param  mn    塗りつぶされる輝度値の最小値
@param  mx    塗りつぶされる輝度値の最大値
@param  cc    塗りつぶしの輝度値
@param  mode  8 または -8: 8近傍，その他: 4近傍でつなぐ
@return MSGraph_Paint3DScanline() の戻り値
*/
template <typename T>  int  MSGraph_Paint3D(MSGraph<T> vp, int x, int y, int z, int mn, int mx, int cc, int mode=8)
{
    return MSGraph_Paint3DScanline(vp, x, y, z, mn, mx, cc, mode);
}


/**
<code>template &lt;typename T&gt;  void  MSGraph_Line(MSGraph&lt;T&gt; vp, int x1, int y1, int x2, int y2, int cc)</code>

2Dのラインの描画．点(x1,y1) から点(x2,y2)へ濃度 cc の線を引く．@n
座標の範囲チェックあり．

@param  vp      操作対象となるグラフィックデータ構造体．
@param  x1, y1  線の始点の座標．
@param  x2, y2  線の終点の座標．
@param  cc      線の濃度．

@par 使用例
@code
    MSGraph_Line(vp, 100, 200, 300, 300, 200);   // (100,200)から(300,300)へ濃度 200の線を引く 
@endcode
*/
template <typename T>  void  MSGraph_Line(MSGraph<T> vp, int x1, int y1, int x2, int y2, int cc)
{
    int  thresh=0, index;
    int  xunit=1;
    int  yunit=1;
    int  xdiff=x2-x1;
    int  ydiff=y2-y1;

    if (xdiff<0) {
        xdiff = -xdiff;
        xunit = -1;
    }
    if (ydiff<0) {
        ydiff = -ydiff;
        yunit = -1;
    }

    if (xdiff>ydiff) {
        for (index=0; index<xdiff+1; index++) {
            if (x1>=0 && x1<vp.xs && y1>=0 && y1<vp.ys) {
                vp.point(x1, y1) = (T)cc;
            }
            x1 = x1 + xunit;
            thresh = thresh + ydiff;
            if (thresh>=xdiff) {
                thresh = thresh - xdiff;
                y1 = y1 + yunit;
            }
        }
    }
    else {
        for (index=0; index<ydiff+1; index++) {
            if (x1>=0 && x1<vp.xs && y1>=0 && y1<vp.ys) {
                vp.point(x1, y1) = (T)cc;
            }
            y1 = y1 + yunit;
            thresh = thresh + xdiff;
            if (thresh>=ydiff) {
                thresh = thresh - ydiff;
                x1 = x1 + xunit;
            }
        }
    }
}   


/**
<code>template &lt;typename T&gt;  int  MSGraph_Triangle(MSGraph&lt;T&gt; vp, int x1, int y1, int x2, int y2, int x3, int y3, int cc, int mode=OFF)</code>

2Dの三角形の描画．

点(x1,y1),(x2,y2),(x3,y3)の三点を頂点とした三角形を描く．@n
線の濃度は cc． modeが 1以上なら，三角形の内部を塗りつぶす．

@param  vp     操作対象となるグラフィックデータ構造体．
@param  x1,y1  三角形の頂点1の座標．
@param  x2,y2  三角形の頂点2の座標．
@param  x3,y3  三角形の頂点3の座標．
@param  cc     線の濃度．
@param  mode   ON なら三角形の内部の vp.zero〜cc-1 をccで塗りつぶす．

@retval JBXL_NORMAL  正常終了 (塗りつぶさなかった場合を含む)．
@retval 負の値       塗りつぶしに失敗した (MSGraph_Paint() の戻り値)．輪郭は描かれ，内部は変更されない．

@par 使用例
@code
// (100,100),(100,200),(200,100)を頂点とした三角形(直角三角形)を描き，内部を塗りつぶす 
triangle(vp, 100, 100, 100, 200, 200, 100, 1000, 1);
@endcode

*/
template <typename T>  int  MSGraph_Triangle(MSGraph<T> vp, int x1, int y1, int x2, int y2, int x3, int y3, int cc, int mode=OFF)
{
    MSGraph_Line(vp, x1, y1, x2, y2, cc);
    MSGraph_Line(vp, x2, y2, x3, y3, cc);
    MSGraph_Line(vp, x3, y3, x1, y1, cc);

    if (mode==ON) {
        int ret = MSGraph_Paint(vp, (x1+x2+x3)/3, (y1+y2+y3)/3, (int)vp.zero, cc-1, cc, 4);
        if (ret<0) return ret;
    }
    return JBXL_NORMAL;
}


/**
<code>template &lt;typename T&gt; int  MSGraph_Box(MSGraph&lt;T&gt; vp, int x1, int y1, int x2, int y2, int cc, int mode=OFF)</code>

点(x1,y1)-(x2,y2)を対角とした四角形を描く．線の濃度は cc．@n
modeが 1以上なら，四角形の内部を塗りつぶす．

@param  vp              操作対象となるグラフィックデータ構造体．
@param (x1,y1),(x2,y2)  四角形の対角の座標．
@param cc               線の濃度．
@param mode             @b ON なら四角形の内部の vp.zero〜cc-1 をccで塗りつぶす．

@retval JBXL_NORMAL  正常終了 (塗りつぶさなかった場合を含む)．
@retval 負の値       塗りつぶしに失敗した (MSGraph_Paint() の戻り値)．輪郭は描かれ，内部は変更されない．

@par 使用例
@code
box(vp, 100, 100, 200, 200, 1000, 0);  // 100,100),(200,200)を対角とした四角形を描く 
@endcode
*/
template <typename T> int  MSGraph_Box(MSGraph<T> vp, int x1, int y1, int x2, int y2, int cc, int mode=OFF)
{
    MSGraph_Line(vp, x1, y1, x2, y1, cc);
    MSGraph_Line(vp, x2, y1, x2, y2, cc);
    MSGraph_Line(vp, x2, y2, x1, y2, cc);
    MSGraph_Line(vp, x1, y2, x1, y1, cc);

    if (mode==ON) {
        int ret = MSGraph_Paint(vp, (x1+x2)/2, (y1+y2)/2, (int)vp.zero, cc-1, cc, 4);
        if (ret<0) return ret;
    }
    return JBXL_NORMAL;
}


/**
<code>template &lt;typename T&gt;  void  MSGraph_Line3D(MSGraph&lt;T&gt; vp, int x1, int y1, int z1, int x2, int y2, int z2, int cc)</code>

3Dのラインの描画．点(x1,y1,z1)から点(x2,y2,z2)へ濃度 ccの線を引く．@n
座標の範囲チェックあり．

@param vp          操作対象となるグラフィックデータ構造体．
@param x1, y1, z1  線の始点の座標．
@param x2, y2, z2  線の終点の座標．
@param cc          線の濃度．
*/
template <typename T>  void  MSGraph_Line3D(MSGraph<T> vp, int x1, int y1, int z1, int x2, int y2, int z2, int cc)
{
    int   i;
    int   xx, yy, zz, dx, dy, dz;
    int   ux=1, uy=1, uz=1;
    int   sx=0, sy=0, sz=0;

    dx = x2 - x1;
    dy = y2 - y1;
    dz = z2 - z1;

    if (dx<0) {
        dx = -dx;
        ux = -1;
    }
    if (dy<0) {
        dy = -dy;
        uy = -1;
    }
    if (dz<0) {
        dz = -dz;
        uz = -1;
    }

    xx = x1;
    yy = y1;
    zz = z1;

    if (xx>=0 && xx<vp.xs && yy>=0 && yy<vp.ys && zz>=0 && zz<vp.zs) {
        vp.point(xx, yy, zz) = (T)cc;
    }
    if (dx>=dy && dx>=dz) {
        for (i=1; i<=dx; i++) {
            xx = xx + ux;
            sy = sy + dy;
            sz = sz + dz;
            if (sy>dx) {
                sy = sy - dx;
                yy = yy + uy;
            }
            if (sz>dx) {
                sz = sz - dx;
                zz = zz + uz;
            }
            if (xx>=0 && xx<vp.xs && yy>=0 && yy<vp.ys && zz>=0 && zz<vp.zs) {
                vp.point(xx, yy, zz) = (T)cc;
            }
        }
    }
    else if (dy>dx && dy>=dz) {
        for (i=1; i<=dy; i++) {
            yy = yy + uy;
            sx = sx + dx;
            sz = sz + dz;
            if (sx>dy) {
                sx = sx - dy;
                xx = xx + ux;
            }
            if (sz>dy) {
                sz = sz - dy;
                zz = zz + uz;
            }
            if (xx>=0 && xx<vp.xs && yy>=0 && yy<vp.ys && zz>=0 && zz<vp.zs) {
                vp.point(xx, yy, zz) = (T)cc;
            }
        }
    }
    else {
        for (i=1; i<=dz; i++) {
            zz = zz + uz;
            sx = sx + dx;
            sy = sy + dy;
            if (sx>dz) {
                sx = sx - dz;
                xx = xx + ux;
            }
            if (sy>dz) {
                sy = sy - dz;
                yy = yy + uy;
            }
            if (xx>=0 && xx<vp.xs && yy>=0 && yy<vp.ys && zz>=0 && zz<vp.zs) {
                vp.point(xx, yy, zz) = (T)cc;
            }
        }
    }
}


/**
<code>template &lt;typename T&gt;  int  MSGraph_Circle(MSGraph&lt;T&gt; vp, int x, int y, int r, int cc, int mode=OFF)</code>

2Dの円の描画．点(x,y)を中心に半径rで濃度 ccの円を書く．

@param  vp    操作対象となるグラフィックデータ構造体．
@param  x, y  円の中心の座標．
@param  r     円の半径．
@param  cc    線の濃度．
@param  mode  @b ON なら円の内部の vp.zero〜cc-1 をccで塗りつぶす．

@retval JBXL_NORMAL              正常終了 (r<=0 で何も描かなかった場合を含む)．
@retval JBXL_GRAPH_MEMORY_ERROR  作業領域を確保できない．何も描かない．
@retval 負の値                   塗りつぶしに失敗した (MSGraph_Paint() の戻り値)．円周は描かれ，内部は変更されない．
*/
template <typename T>  int  MSGraph_Circle(MSGraph<T> vp, int x, int y, int r, int cc, int mode=OFF)
{
    double yy, dy, dt;
    int i, nn, cx;
    int ix, iy, ux=1;
    int *px, *py;

    if (r<=0) return JBXL_NORMAL;

    px = (int*)malloc(sizeof(int)*(r+1));
    py = (int*)malloc(sizeof(int)*(r+1));
    if (px==NULL || py==NULL) {
        if (px!=NULL) free(px);
        if (py!=NULL) free(py);
        return JBXL_GRAPH_MEMORY_ERROR;
    }
    memset(px, 0, sizeof(int)*(r+1));
    memset(py, 0, sizeof(int)*(r+1));

    ix = 0;
    iy = r;
    yy = (double)r;
    nn = 0;
    px[0] = ix;
    py[0] = iy;

    cx = (y+iy)*vp.xs + (x+ix);
    if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.gp[cx] = (T)cc;
    while(iy>=ix) {
        ix = ix + ux;
        dt = -ux/yy;
        dy = ix*dt;
        yy = yy + dy;
        iy = (int)yy;

        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
        nn++;
        px[nn] = ix;
        py[nn] = iy;
    }

    for (i=0; i<=nn; i++) {
        ix = py[nn-i];
        iy = px[nn-i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix =  py[i];
        iy = -px[i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix =  px[nn-i];
        iy = -py[nn-i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix = -px[i];
        iy = -py[i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix = -py[nn-i];
        iy = -px[nn-i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix = -py[i];
        iy =  px[i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    for (i=0; i<=nn; i++) {
        ix = -px[nn-i];
        iy =  py[nn-i];
        if (x+ix>=0 && x+ix<vp.xs && y+iy>=0 && y+iy<vp.ys) vp.point(x+ix, y+iy) = (T)cc;
    }

    int ret = JBXL_NORMAL;
    if (mode==ON) {
        ret = MSGraph_Paint(vp, x, y, (int)vp.zero, cc-1, cc, 4);
        if (ret>=0) ret = JBXL_NORMAL;
    }

    free(px);
    free(py);
    return ret;
}


/**
<code>template &lt;typename T&gt;</code>
int  MSGraph_Circle3D(MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int cc, int mode=OFF)

3D円の描画．
 
@param vp    操作対象となるグラフィックデータ構造体．
@param ox    円の中心の座標ベクトル．
@param ex    円の中心の法線ベクトル．
@param rr    円の半径．
@param cc    線の濃度．
@param mode  @b ON なら円の内部の vp.zero〜cc-1 をccで塗りつぶす．

@retval JBXL_NORMAL  正常終了．
@retval 負の値       作業領域を確保できない，または塗りつぶしに失敗した．vp は変更しない．
*/
template <typename T>  int  MSGraph_Circle3D(MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int cc, int mode=OFF)
{
    MSGraph<T>  xp(2*rr+3, 2*rr+3);
    if (xp.gp==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    Vector<> oz((xp.xs-1)/2., (xp.ys-1)/2., 0.0);

    int ret = MSGraph_Circle(xp, rr+1, rr+1, rr, cc, mode);
    if (ret>=0) Local2World(vp, xp, ox, oz, ex);     // 作業画像に描けた場合だけ vp に書き込む
    xp.free();
    return ret;
}



/**
<code>template &lt;typename T&gt;  int  MSGraph_Pool(MSGraph&lt;T&gt; vp, Vector&lt;&gt; a, Vector&lt;&gt; b, int rr, int cc)</code>

3D円柱の描画．中身はccで塗りつぶされる．

@param vp  操作対象となるグラフィックデータ構造体．
@param a   円柱上面の円の中心の座標ベクトル．
@param b   円柱底面の円の中心の座標ベクトル．
@param rr  円柱の半径．
@param cc  線と塗りつぶしの濃度．

@retval JBXL_NORMAL  正常終了．
@retval 負の値       作業領域を確保できない，または塗りつぶしに失敗した．vp は変更しない．
*/
template <typename T>  int  MSGraph_Pool(MSGraph<T> vp, Vector<> a, Vector<> b, int rr, int cc)
{
    int  i, cz;
    Vector<>   ox, oz;
    MSGraph<T> xp, pp;

    ox = a - b;
    ox.norm();
    xp.set(2*rr+3, 2*rr+3, (int)(ox.n + 0.5));
    if (xp.gp==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    pp = xp;
    for (i=0; i<xp.zs; i++) {
        cz = i*xp.xs*xp.ys;
        pp.gp = &(xp.gp[cz]);
        int ret = MSGraph_Circle(pp, rr+1, rr+1, rr, cc, ON);
        if (ret<0) {            // 作業画像に描けなかったので vp には書き込まない
            xp.free();
            return ret;
        }
    }

    oz.set((xp.xs-1)/2.0, (xp.ys-1)/2.0, (xp.zs-1)/2.0);
    Local2World(vp, xp, (a+b)/2.0, oz, ox);
    xp.free();
    return JBXL_NORMAL;
}


/**
<code>template &lt;typename T&gt;</code>
int  MSGraph_Torus(MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int ra, int cc)

3Dトーラスの描画．中身はccで塗りつぶされる．

@param vp  操作対象となるグラフィックデータ構造体．
@param ox  トーラスの中心の座標ベクトル．
@param ex  トーラスの中心の法線ベクトル．
@param rr  トーラスの半径(トーラスの中心から断面の円の中心まで)．
@param ra  トーラスの断面の円の半径
@param cc  線と塗りつぶしの濃度．

@retval JBXL_NORMAL  正常終了．
@retval 負の値       作業領域を確保できない，または塗りつぶしに失敗した．vp は変更しない．
*/
template <typename T>
    int  MSGraph_Torus(MSGraph<T> vp, Vector<> ox, Vector<> ex, int rr, int ra, int cc)
{
    int  i, nn;
    double  dt, th, xx, yy, zz, sn, cs;
    MSGraph<T> xp;
    Vector<>   ve, vo, vz;

    xp.set(2*(rr+ra)+3, 2*(rr+ra)+3, 2*ra+3);
    if (xp.gp==NULL) return JBXL_GRAPH_MEMORY_ERROR;
    nn = (int)(2.0*PI*(rr+ra)*2 + 0.5);
    dt = 2.0*PI/nn;

    zz = (xp.zs-1)/2.0;
    for (i=0; i<nn; i++) {
        th = dt*i;
        sn = sin(th);
        cs = cos(th);
        xx = (xp.xs-1)/2.0 + rr*cs;
        yy = (xp.ys-1)/2.0 - rr*sn;
        vo.set(xx, yy, zz);
        ve.set(sn, cs, 0.0);
        int ret = MSGraph_Circle3D(xp, vo, ve, ra, cc, ON);
        if (ret<0) {            // 作業画像に描けなかったので vp には書き込まない
            xp.free();
            return ret;
        }
    }
    vz.set((xp.xs-1)/2., (xp.ys-1)/2., (xp.zs-1)/2.);

    Local2World(vp, xp, ox, vz, ex);
    xp.free();

    return JBXL_NORMAL;
}


/**
<code>template &lt;typename T&gt;  void  MSGraph_Sphere(MSGraph&lt;T&gt; vp, Vector&lt;&gt; a, int r, int cc, int mode=1)</code>

球の描画．境界チェックあり．

@param  vp    操作対象となるグラフィックデータ構造体．
@param  a     球の中心の座標ベクトル．
@param  r     球の半径．
@param  cc    線と塗りつぶしの濃度(mode=1のとき)
@param  mode  モード．@n
              @b  1: 円を重ねて球を作る．中身はccで塗りつぶされる．それぞれの円の中心が，領域内にないと塗りつぶしに失敗する．@n
              @b -1: 極座標で球を作る．vpとの境界に壁を作る．set_vPoint()を使用． @n
              @b それ以外: 極座標で球を作る．set_vPoint()を使用．
*/
template <typename T>  void  MSGraph_Sphere(MSGraph<T> vp, Vector<> a, int r, int cc, int mode=1)
{
    int i, j, k, rx, nn, s=1;   // s: 壁を作る場合の境界からの距離
    double th, fi, cs, sn, cf, sf, dt;
    double xx, yy, zz;
    MSGraph<T> xp;
 
    if (mode==1) {
        xp = vp;
        for (k=(int)(a.z-r+0.5); k<=(int)(a.z+r+0.5); k++) {
            if (k>=0 && k<vp.zs) {
                xp.gp = &vp.gp[k*vp.xs*vp.ys];
                rx = (int)(sqrt(r*r-(a.z-k)*(a.z-k))+0.5);
                MSGraph_Circle(xp, (int)(a.x+0.5), (int)(a.y+0.5), rx, cc, ON);
            }
        }   
    }
    else {
        nn = (int)(2*PI*r + 0.5)*2;
        dt = PI/nn;
        for (i=0; i<=nn; i++) {
            th = dt*i;
            sn = sin(th);
            cs = cos(th);
            zz = r*cs + a.z;
            if (mode==-1) {
                if (zz<s)        zz = s;
                if (zz>vp.zs-s-1) zz = vp.zs - s - 1;
            }
            for (j=0; j<=2*nn; j++) {
                fi = dt*j;
                cf = cos(fi);
                sf = sin(fi);
                xx = r*sn*cf + a.x;
                yy = r*sn*sf + a.y;
                if (mode==-1) {
                    if (xx<s)        xx = s;
                    if (yy<s)        yy = s;
                    if (xx>vp.xs-s-1) xx = vp.xs - s - 1;
                    if (yy>vp.ys-s-1) yy = vp.ys - s - 1;
                }
                vp.set_vPoint(xx, yy, zz, (T)cc, ON);
            }
        }
    }
    return;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  cut_object_MSGraph(MSGraph&lt;T&gt; vp, int mn, int mx, int blank=BOUNDARY_BLANK, bool ecnt=false)</code>

グラフィックデータから mn〜mx の輝度値を持つ部分を抜き出す．

@param  vp     操作対象となるグラフィックデータ構造体．
@param  mn     抜き出す画像の輝度値の最小値．
@param  mx     抜き出す画像の輝度値の最大値．
@param  blank  境界の余白．あそび．
@param  ecnt   カウンタを使用するかどうか．デフォルトは false
 
@return 抜き出されたグラフィックデータ．rboundメンバに境界情報が入る．
*/
template <typename T>  MSGraph<T>  cut_object_MSGraph(MSGraph<T> vp, int mn, int mx, int blank=BOUNDARY_BLANK, bool ecnt=false)
{
    int  i, j, k, n;
    int  cx, cy, cz, cp;
    int  ax, ay, az, ap;
    MSGraph<T> xp;  // = new MSGraph<T>();

    xp.init();
    RBound<int> rb(vp.xs-1, 0, vp.ys-1, 0, vp.zs-1, 0);
    RBound<int> rx(0, vp.xs-1, 0, vp.ys-1, 0, vp.zs-1);
    CVCounter* counter = NULL;

    if (ecnt) counter = GetUsableGlobalCounter();
    if (counter!=NULL) {
        if (counter->isCanceled()) {
            xp.state = JBXL_GRAPH_CANCEL;
            return xp;
        }
        counter->SetMax(vp.zs*2);
    }

    ap = vp.xs*vp.ys;
    n  = 0;
    for (k=0; k<vp.zs; k++) {
        az = ap*k;
        for (j=0; j<vp.ys; j++) {
            ay = az + vp.xs*j;
            for (i=0; i<vp.xs; i++) {
                ax = ay + i;
                if (vp.gp[ax]>=(T)mn && vp.gp[ax]<=(T)mx) {
                    n++;
                    rb.fusion(i, j, k);
                }
            }
        }
    
        // Counter
        if (counter!=NULL) {    
            counter->StepIt();
            if (counter->isCanceled()) {
                xp.state = JBXL_GRAPH_CANCEL;
                return xp;
            }
        }
    }

    if (n==0) {
        xp.state = JBXL_GRAPH_NODATA_ERROR;
        return xp;
    }

    if (blank>0) rb.enlarge(blank);
    rb.commonarea(rx);

    xp.set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, vp.zero, vp.base, vp.RZxy);
    if (xp.isNull()) {
        xp.state = JBXL_GRAPH_MEMORY_ERROR;
        return xp;
    }
    xp.rbound = rb;
    xp.min    = (T)mx;
    xp.max    = (T)mn;
    xp.color  = vp.color;

    cp = xp.xs*xp.ys;
    for (k=0; k<xp.zs; k++) {
        cz = cp*k;
        az = ap*(k+rb.zmin);
        for (j=0; j<xp.ys; j++) {
            cy = cz + xp.xs*j;
            ay = az + vp.xs*(j+rb.ymin);
            for (i=0; i<xp.xs; i++) {
                cx = cy + i;
                ax = ay + (i+rb.xmin);
                if (vp.gp[ax]>=(T)mn && vp.gp[ax]<=(T)mx) {
                    xp.gp[cx] = vp.gp[ax];
                    xp.max = Max(xp.max, xp.gp[cx]);
                    xp.min = Min(xp.min, xp.gp[cx]);
                }
            }
        }

        // Counter
        if (counter!=NULL) {
            counter->StepIt();
            if (counter->isCanceled()) {
                xp.state = JBXL_GRAPH_CANCEL;
                return xp;
            }
        }
    }

    xp.rbound.cutdown(vp.rbound);

    return xp;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  cut_object_MSGraph(MSGraph&lt;T&gt; vp, int mn, int mx, RBound&lt;int&gt; rbound, int blank=BOUNDARY_BLANK, bool ecnt=false)</code>

グラフィックデータから rboundの範囲で mn〜mx の輝度値を持つ部分を抜き出す．

@param  vp      操作対象となるグラフィックデータ構造体．
@param  mn      抜き出す画像の輝度値の最小値．
@param  mx      抜き出す画像の輝度値の最大値．
@param  rbound  切り抜き対象の範囲
@param  blank   境界の余白．余裕．
@param  ecnt    カウンタを使用するかどうか．デフォルトは false
 
@return 抜き出されたグラフィックデータ．rboundメンバに境界情報が入る．
*/
template <typename T>  MSGraph<T>  cut_object_MSGraph(MSGraph<T> vp, int mn, int mx, RBound<int> rbound, int blank=BOUNDARY_BLANK, bool ecnt=false)
{
    int  i, j, k, n;
    int  cx, cy, cz, cp;
    int  ax, ay, az, ap;
    MSGraph<T> xp;  // = new MSGraph<T>();

    xp.init();
    RBound<int> rb(vp.xs-1, 0, vp.ys-1, 0, vp.zs-1, 0);
    RBound<int> rx(0, vp.xs-1, 0, vp.ys-1, 0, vp.zs-1);
    CVCounter* counter = NULL;

    if (ecnt) counter = GetUsableGlobalCounter();
    if (counter!=NULL) {
        if (counter->isCanceled()) {
            xp.state = JBXL_GRAPH_CANCEL;
            return xp;
        }
        counter->SetMax(vp.zs*2);
    }

    rbound.commonarea(rx);
    ap = vp.xs*vp.ys;
    n  = 0;
    for (k=rbound.zmin; k<=rbound.zmax; k++) {
        az = ap*k;
        for (j=rbound.ymin; j<=rbound.ymax; j++) {
            ay = az + vp.xs*j;
            for (i=rbound.xmin; i<=rbound.xmax; i++) {
                ax = ay + i;
                if (vp.gp[ax]>=(T)mn && vp.gp[ax]<=(T)mx) {
                    n++;
                    rb.fusion(i, j, k);
                }
            }
        }

        // Counter
        if (counter!=NULL) {    
            counter->StepIt();
            if (counter->isCanceled()) {
                xp.state = JBXL_GRAPH_CANCEL;
                return xp;
            }
        }
    }

    if (n==0) {
        xp.state = JBXL_GRAPH_NODATA_ERROR;
        return xp;
    }

    if (blank>0) rb.enlarge(blank);
    rb.commonarea(rbound);

    xp.set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, vp.zero, vp.base, vp.RZxy);
    if (xp.isNull()) {
        xp.state = JBXL_GRAPH_MEMORY_ERROR;
        return xp;
    }
    xp.rbound = rb;
    xp.min    = (T)mx;
    xp.max    = (T)mn;
    xp.color  = vp.color;

    cp = xp.xs*xp.ys;
    for (k=0; k<xp.zs; k++) {
        cz = cp*k;
        az = ap*(k+rb.zmin);
        for (j=0; j<xp.ys; j++) {
            cy = cz + xp.xs*j;
            ay = az + vp.xs*(j+rb.ymin);
            for (i=0; i<xp.xs; i++) {
                cx = cy + i;
                ax = ay + i + rb.xmin;
                if (vp.gp[ax]>=(T)mn && vp.gp[ax]<=(T)mx) {
                    xp.gp[cx] = vp.gp[ax];
                    xp.max = Max(xp.max, xp.gp[cx]);
                    xp.min = Min(xp.min, xp.gp[cx]);
                }
            }
        }

        // Counter
        if (counter!=NULL) {
            counter->StepIt();
            if (counter->isCanceled()) {
                xp.state = JBXL_GRAPH_CANCEL;
                return xp;
            }
        }
    }
    xp.rbound.cutdown(vp.rbound);

    return xp;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  cut_object_MSGraph(MSGraph&lt;T&gt; vp, RBound&lt;int&gt; rb, bool ecnt=false)</code>

グラフィックデータから rbound の範囲を抜き出す．

@param vp    操作対象となるグラフィックデータ構造体．
@param rb    切り抜き対象の範囲
@param ecnt  カウンタを使用するかどうか．デフォルトは false
 
@return 抜き出されたグラフィックデータ．rboundメンバに境界情報が入る．
*/
template <typename T>  MSGraph<T>  cut_object_MSGraph(MSGraph<T> vp, RBound<int> rb, bool ecnt=false)
{
    int  i, j, k;
    int  cx, cy, cz, cp;
    int  ax, ay, az, ap;
    MSGraph<T> xp;  // = new MSGraph<T>();

    xp.init();
    RBound<int> rx(0, vp.xs-1, 0, vp.ys-1, 0, vp.zs-1);
    CVCounter* counter = NULL;

    if (ecnt) counter = GetUsableGlobalCounter();
    if (counter!=NULL) {
        if (counter->isCanceled()) {
            xp.state = JBXL_GRAPH_CANCEL;
            return xp;
        }
        counter->SetMax(vp.zs*2);
    }

    rb.commonarea(rx);
    xp.set(rb.xmax-rb.xmin+1, rb.ymax-rb.ymin+1, rb.zmax-rb.zmin+1, vp.zero, vp.base, vp.RZxy);
    if (xp.isNull()) {
        xp.state = JBXL_GRAPH_MEMORY_ERROR;
        return xp;
    }
    xp.rbound = rb;
    xp.color  = vp.color;

    ap = vp.xs*vp.ys;
    cp = xp.xs*xp.ys;

    for (k=0; k<xp.zs; k++) {
        cz = cp*k;
        az = ap*(k+rb.zmin);
        for (j=0; j<xp.ys; j++) {
            cy = cz + xp.xs*j;
            ay = az + vp.xs*(j+rb.ymin);
            for (i=0; i<xp.xs; i++) {
                cx = cy + i;
                ax = ay + i + rb.xmin;
                xp.gp[cx] = vp.gp[ax];
                
                if (cx==0) xp.max = xp.min = xp.gp[cx];
                else {
                    xp.max = Max(xp.max, xp.gp[cx]);
                    xp.min = Min(xp.min, xp.gp[cx]);
                }
            }
        }

        // Counter
        if (counter!=NULL) {
            counter->StepIt();
            if (counter->isCanceled()) {
                xp.state = JBXL_GRAPH_CANCEL;
                return xp;
            }
        }
    }
    xp.rbound.cutdown(vp.rbound);

    return xp;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  zoom_MSGraph(MSGraph&lt;T&gt; vp, double zm, int mode=ON)</code>

2Dグラフィックデータ拡大する．

@param  vp   -- 変換する Vector型単純グラフィックデータ．
@param  zm   -- 倍率．
@param  mode -- モード．@b ON: 線形補間．@b その他: 単純拡大

@return 拡大したグラフィックデータ．
*/
template <typename T>  MSGraph<T>  zoom_MSGraph(MSGraph<T> vp, double zm, int mode=ON)
{
    int  xss, yss, ps, pz, py;
    MSGraph<T> vx;

    vx.init();

    if (vp.gp==NULL) {
        vx.state = JBXL_GRAPH_NODATA_ERROR;
        return vx;
    }
    if (zm==0.0) {
        vx.state = JBXL_GRAPH_IVDARG_ERROR;
        return vx;
    }
    else if (zm<0.0) zm = -zm;

    xss = (int)(vp.xs*zm) + 1;
    yss = (int)(vp.ys*zm) + 1;

    vx.set(xss, yss, vp.zs);
    if (vx.isNull()) return vx;
    vx.color = vp.color;

    ps = xss*yss;

    if (mode==ON) {
        int    ii, jj, kk, ll;
        double xx, yy, al, bt;

        for(int k=0; k<vx.zs; k++) {
            pz = k*ps;
            for(int j=0; j<yss; j++) {
                py = pz + j*xss;
                for(int i=0; i<xss; i++) {
                    xx = i/zm;
                    yy = j/zm;
                    ii = (int)xx;
                    jj = (int)yy;
                    if (ii>=vp.xs) ii = vp.xs - 1;
                    if (jj>=vp.ys) jj = vp.ys - 1;

                    kk = ii + 1;
                    ll = jj + 1;
                    if (kk>=vp.xs) kk = vp.xs - 1;
                    if (ll>=vp.ys) ll = vp.ys - 1;

                    if (xx>=0.) al = xx - ii;
                    else        al = 0.;
                    if (yy>=0.) bt = yy - jj;
                    else        bt = 0.;

                    vx.gp[py+i] = (T)((1.-al)*(1.-bt)*vp.point(ii, jj, k) + al*(1.-bt)*vp.point(kk, jj, k) 
                                                        + (1.-al)*bt*vp.point(ii, ll, k) + al*bt*vp.point(kk, ll, k) + 0.5);
                }
            }
        }
    }

    else {
        int ii, jj;

        for(int k=0; k<vx.zs; k++) {
            pz = k*ps;
            for(int j=0; j<yss; j++) {
                py = pz + j*xss;
                for(int i=0; i<xss; i++) {
                    ii = (int)(i/zm);
                    jj = (int)(j/zm);
                    if (ii>=vp.xs) ii = vp.xs - 1;      // 拡大後の大きさは vp.xs*zm+1 なので，最後の列・行は範囲外になる
                    if (jj>=vp.ys) jj = vp.ys - 1;
                    vx.gp[py+i] = vp.point(ii, jj, k);
                }
            }
        }
    }

    return vx;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  reduce_MSGraph(MSGraph&lt;T&gt; vp, double rc, int mode=ON)</code>

画像 vp の幅と高さを 1/rc にした画像を作る（rc が 2 なら半分の大きさ）．Z 方向は変えない．rc の符号は無視する．戻り値は要 free()．

@param  vp    元の画像．変更しない
@param  rc    縮小の比率．0 は不可
@param  mode  ON: 対応する範囲の画素の平均を使う，OFF: 対応する 1画素の値を使う
@return 縮小した画像．失敗した場合は gp が NULL で，state にエラー番号が入る
*/
template <typename T>  MSGraph<T>  reduce_MSGraph(MSGraph<T> vp, double rc, int mode=ON)
{
    int  xss, yss, ps, pz, py;
    MSGraph<T> vx;

    vx.init();

    if (vp.gp==NULL) {
        vx.state = JBXL_GRAPH_NODATA_ERROR;
        return vx;
    }
    if (rc==0.0) {
        vx.state = JBXL_GRAPH_IVDARG_ERROR;
        return vx;
    }
    else if (rc<0.0) rc = -rc;

    xss = (int)(vp.xs/rc);
    yss = (int)(vp.ys/rc);

    vx.set(xss, yss, vp.zs);
    if (vx.isNull()) return vx;
    vx.color = vp.color;

    ps = xss*yss;

    if (mode==ON) {
        int ii, jj, kk, ll, ss, nn;

        for(int z=0; z<vx.zs; z++) {
            pz = z*ps;
            for(int j=0; j<yss; j++) {
                py = pz + j*xss;
                for(int i=0; i<xss; i++) {
                    ii = (int)(i*rc);
                    jj = (int)(j*rc);
                    if (ii>=vp.xs) ii = vp.xs - 1;
                    if (jj>=vp.ys) jj = vp.ys - 1;

                    ss = nn = 0;
                    for(int l=jj; l<jj+(int)rc; l++) {
                        ll = l;
                        if (ll>=vp.ys) ll = vp.ys - 1;
                        for(int k=ii; k<ii+(int)rc; k++) {
                            kk = k;
                            if (kk>=vp.xs) kk = vp.xs - 1;
                            ss += vp.point(kk, ll, z);
                            nn++;
                        }
                    }
                    vx.gp[py+i] = ss/nn;
                }
            }
        }
    }

    else {
        int ii, jj;

        for(int k=0; k<vx.zs; k++) {
            pz = k*ps;
            for(int j=0; j<yss; j++) {
                py = pz + j*xss;
                for(int i=0; i<xss; i++) {
                    ii = (int)(i*rc);
                    jj = (int)(j*rc);
                    if (ii>=vp.xs) ii = vp.xs - 1;
                    if (jj>=vp.ys) jj = vp.ys - 1;
                    vx.gp[py+i] = vp.point(ii, jj, k);
                }
            }
        }
    }

    return vx;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  rotate_MSGraph(MSGraph&lt;T&gt; vp, int xs, int ys, double cst, double snt, int mode=ON)</code>

反時計回りに画像を回転させる．戻り値は要 free()．

失敗した場合は，画像データを持たない（gp==NULL）MSGraph を返し，state にエラーを設定する．

@param  vp    元の画像．変更しない
@param  xs    出力する画像の横の画素数
@param  ys    出力する画像の縦の画素数
@param  cst   回転角の余弦
@param  snt   回転角の正弦
@param  mode  ON: 周囲の 4画素から線形補間する，OFF: 対応する 1画素の値を使う
@return 回転した画像．元の画像の外になる画素は vp.zero
@retval JBXL_GRAPH_IVDARG_ERROR @b state vp に画像が無い，vp の大きさ（深さ zs を含む）が不正，xs, ys が正でない，又は cst, snt が有限でない．
@retval JBXL_GRAPH_MEMORY_ERROR @b state 出力の画像が扱える大きさ（isValidMSGraphSize()）を超える，又はメモリを確保できない．
*/
template <typename T>  MSGraph<T>  rotate_MSGraph(MSGraph<T> vp, int xs, int ys, double cst, double snt, int mode=ON)
{
    MSGraph<T> vs;
    T   pt;
    int  i, j, m, n;
    int  ps, px, pz;
    double u, t, x, y, a, b;

    if (vp.isNull() || !isValidMSGraphSize(vp.xs, vp.ys, vp.zs, sizeof(T)) || xs<=0 || ys<=0 ||
                       !(fabs(cst)<=DBL_MAX) || !(fabs(snt)<=DBL_MAX)) {
        vs.state = JBXL_GRAPH_IVDARG_ERROR;
        return vs;
    }

    vs.set(xs, ys, vp.zs, vp.zero, vp.base);
    if (vs.isNull()) return vs;
    vs.color = vp.color;

    ps = vs.xs*vs.ys;

    for (int k=0; k<vs.zs; k++) {
        pz = k*ps;
        for (int jj=0; jj<vs.ys; jj++) {
            px = pz + jj*vs.xs;
            for (int ii=0; ii<vs.xs; ii++) {
                u = ii - (vs.xs-1)/2.;
                t = (vs.ys-1)/2. - jj;
                x =   u*cst + t*snt;
                y = - u*snt + t*cst;
                a = x + (vp.xs-1)/2.;
                b = (vp.ys-1)/2. - y;
                
                // int で表現できない値を変換しないように，画像の範囲を double で調べる（NaN も範囲外になる）
                if (!(a>-1. && a<vp.xs && b>-1. && b<vp.ys)) {
                    pt = vs.zero;
                }
                else {
                    i = (int)a;
                    j = (int)b;
                    if (mode==ON) {
                        if (a>=0.) a = a - i;
                        else       a = 0.;
                        if (b>=0.) b = b - j;
                        else       b = 0.;

                        m = i + 1;
                        n = j + 1;
                        if (m>=vp.xs) m = vp.xs - 1;
                        if (n>=vp.ys) n = vp.ys - 1;
                        pt = (T)((1.-a)*(1.-b)*vp.point(i, j, k) + (1.-a)*b*vp.point(i, n, k) 
                                                                 + a*(1.-b)*vp.point(m, j, k) + a*b*vp.point(m, n, k) + 0.5);
                    }
                    else {
                        pt = vp.point(i, j, k);
                    }
                }
                vs.gp[px+ii] = pt;
            }
        }
    }
    return vs;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  rotate_MSGraph(MSGraph&lt;T&gt; vp, double th, int mode=ON)</code>

画像 vp を角度 th（ラジアン，正の値で反時計回り）で回転した画像を作る．
画像の縦と横の大きさは，どちらも元の画像の対角線の長さ（切捨て）+ 1 にする．戻り値は要 free()．

失敗した場合は，画像データを持たない（gp==NULL）MSGraph を返し，state にエラーを設定する．

@param  vp    元の画像．変更しない
@param  th    回転角（ラジアン）
@param  mode  ON: 周囲の 4画素から線形補間する，OFF: 対応する 1画素の値を使う
@return 回転した画像
@retval JBXL_GRAPH_IVDARG_ERROR @b state vp に画像が無い，vp の大きさ（深さ zs を含む）が正でない，又は th が有限でない．
@retval JBXL_GRAPH_MEMORY_ERROR @b state 回転後の画像が扱える大きさ（isValidMSGraphSize()）を超える，又はメモリを確保できない．
*/
template <typename T>  MSGraph<T>  rotate_MSGraph(MSGraph<T> vp, double th, int mode=ON)
{
    MSGraph<T> vs;

    if (vp.isNull() || vp.xs<=0 || vp.ys<=0 || vp.zs<=0 || !(fabs(th)<=DBL_MAX)) {
        vs.state = JBXL_GRAPH_IVDARG_ERROR;
        return vs;
    }
    double cst = cos(th);
    double snt = sin(th);

    // int の溢れを避けるため，double で計算し，大きさを検査してから int にする．
    long long len = (long long)sqrt((double)vp.xs*vp.xs + (double)vp.ys*vp.ys) + 1;
    if (!isValidMSGraphSize(len, len, vp.zs, sizeof(T))) {
        vs.state = JBXL_GRAPH_MEMORY_ERROR;
        return vs;
    }
    int   xys = (int)len;

    vs = rotate_MSGraph<T>(vp, xys, xys, cst, snt, mode);
    return vs;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  x_reverse_MSGraph(MSGraph&lt;T&gt; vp, bool ecnt=false)</code>

グラフィックデータの x軸を反転させる．

@param  vp    操作対象となるグラフィックデータ構造体．
@param  ecnt  仮想カウンタを使用するか?

@return 反転したグラフィックデータ．
*/
template <typename T>  MSGraph<T>  x_reverse_MSGraph(MSGraph<T> vp, bool ecnt=false)
{
    int  i, j, k, cy, cz;
    MSGraph<T> wp;
    CVCounter* counter = NULL;
    
    wp.init();

    if (ecnt) counter = GetUsableGlobalCounter();
    if (counter!=NULL) {
        if (counter->isCanceled()) {
            wp.state = JBXL_GRAPH_CANCEL;
            return wp;
        }
        counter->SetMax(vp.zs);
    }

    wp.set(vp.xs, vp.ys, vp.zs, vp.zero, vp.base, vp.RZxy);
    if (wp.isNull()) return wp;
    wp.color = vp.color;

    for (k=0; k<vp.zs; k++) {
        cz = k*vp.xs*vp.ys;
        for (j=0; j<vp.ys; j++) {
            cy = cz + j*vp.xs;
            for (i=0; i<vp.xs; i++) {
                wp.gp[cy + i] = vp.gp[cy + vp.xs - 1 - i];
            }
        }

        // Counter
        if (counter!=NULL) {
            counter->StepIt();
            if (counter->isCanceled()) {
                wp.state = JBXL_GRAPH_CANCEL;
                return wp;
            }
        }
    }
    return wp;
}


/**
<code>template &lt;typename T&gt;  void  set_around_MSGraph(MSGraph&lt;T&gt; vp, int cc=0, int size=1)</code>

2Dグラフィックデータの縁の部分の輝度値を ccにする．

@param  vp    操作対象となるグラフィックデータ構造体．
@param  cc    データの縁に設定する輝度値．
@param  size  縁のサイズ
*/
template <typename T>  void  set_around_MSGraph(MSGraph<T> vp, int cc=0, int size=1)
{
    int   i, j, px1, px2;
/*
    for (i=0; i<vp.xs; i++){
        px1 = i;
        px2 = (vp.ys-1)*vp.xs + i;
        vp.gp[px1] = (T)cc;
        vp.gp[px2] = (T)cc;
    }

    for (j=1; j<vp.ys-1; j++){
        px1 = j*vp.xs;
        px2 = (j+1)*vp.xs - 1;
        vp.gp[px1] = (T)cc;
        vp.gp[px2] = (T)cc;
    }
*/
    for(j=0; j<vp.ys; j++) {
        px1 = j*vp.xs; 
        px2 = (j+1)*vp.xs-size;
        for(i=0; i<size; i++) {
            vp.gp[i+px1] = (T)cc; 
            vp.gp[i+px2] = (T)cc;
        }
    }

    for(j=0; j<size; j++) { 
        px1 = j*vp.xs;
        px2 = (j+vp.ys-size)*vp.xs;
        for(i=0; i<vp.xs; i++) vp.gp[i+px1] = (T)cc;
        for(i=0; i<vp.xs; i++) vp.gp[i+px2] = (T)cc;
    }

}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;  grab_MSGraph(MSGraph&lt;T&gt; vp, int x1, int y1, int x2, int y2, int zs=0, int ze=0)</code>

MSGraph<T>型データvpの (x1,y1)-(x2,y2)の矩形部分だけを取り出す．@n
(x1,y1)-(x2,y2)が元のデータの範囲を越える場合は,元のデータに合わせられる．

@param  vp               操作対象グラフィックデータ
@param  (x1,y1),(x2,y2)  矩形の対角の座標．
@param  zs, ze           z軸の範囲

@return 取り出したグラフィックデータ．bound メンバに切り出した範囲が入る．
*/
template <typename T>  MSGraph<T>  grab_MSGraph(MSGraph<T> vp, int x1, int y1, int x2, int y2, int zs=0, int ze=0)
{
    int  i, j, k;
    int  xs, xe, ys, ye;
    int  xsize, ysize, zsize;
    MSGraph<T> xp;

    xp.init();
    xs = Min(x1, x2);
    xe = Max(x1, x2);
    xs = Max(xs, 0);
    xe = Min(xe, vp.xs-1);
    ys = Min(y1, y2);
    ye = Max(y1, y2);
    ys = Max(ys, 0);
    ye = Min(ye, vp.ys-1);
    zs = Max(zs, 0);
    ze = Min(ze, vp.zs-1);

    xsize = xe - xs + 1;
    ysize = ye - ys + 1;
    zsize = ze - zs + 1;

    xp.set(xsize, ysize, zsize, vp.zero, vp.base);
    if (xp.isNull()) return xp;
    xp.color = vp.color;

    xp.max = vp.point(xs, ys, zs);
    xp.min = xp.max;

    for (k=0; k<zsize; k++) {
        for (j=0; j<ysize; j++) {
            for (i=0; i<xsize; i++) {
                T point = vp.point(xs+i, ys+j, zs+k);
                xp.point(i, j, k) = point;
                if      (point>xp.max) xp.max = point;
                else if (point<xp.min) xp.min = point; 
            }
        }
    }
    
    xp.rbound.xmin = vp.rbound.xmin + xs;
    xp.rbound.xmax = vp.rbound.xmin + xe;
    xp.rbound.ymin = vp.rbound.ymin + ys;
    xp.rbound.ymax = vp.rbound.ymin + ye;
    xp.rbound.zmin = vp.rbound.zmin + zs;
    xp.rbound.zmax = vp.rbound.zmin + ze;
    return xp;
}


/**
<code>template &lt;typename T&gt;  MSGraph&lt;T&gt;*  grab_MSGraph(MSGraph&lt;T&gt;* vp, int x1, int y1, int x2, int y2, int zs=0, int ze=0)</code>

MSGraph<T>型データvpの (x1,y1)-(x2,y2)の矩形部分だけを取り出す．@n
(x1,y1)-(x2,y2)が元のデータの範囲を越える場合は,元のデータに合わせられる．@n
輝度値の最大(max)，最小(min) も設定される．

@param  vp               操作対象グラフィックデータ
@param  (x1,y1),(x2,y2)  矩形の対角の座標．
@param  zs, ze           z軸の範囲

@return 取り出したグラフィックデータ．bound メンバに切り出した範囲が入る．
*/
template <typename T>  MSGraph<T>* grab_MSGraph(MSGraph<T>* vp, int x1, int y1, int x2, int y2, int zs=0, int ze=0)
{
    int  i, j, k;
    int  xs, xe, ys, ye;
    int  xsize, ysize, zsize;
    MSGraph<T>* xp = new MSGraph<T>();

    xp->init();
    xs = Min(x1, x2);
    xe = Max(x1, x2);
    xs = Max(xs, 0);
    xe = Min(xe, vp->xs-1);
    ys = Min(y1, y2);
    ye = Max(y1, y2);
    ys = Max(ys, 0);
    ye = Min(ye, vp->ys-1);
    zs = Max(zs, 0);
    ze = Min(ze, vp->zs-1);

    xsize = xe - xs + 1;
    ysize = ye - ys + 1;
    zsize = ze - zs + 1;

    xp->set(xsize, ysize, zsize, vp->zero, vp->base);
    xp->color = vp->color;

    xp->max = vp->point(xs, ys, zs);
    xp->min = xp->max;

    for (k=0; k<zsize; k++) {
        for (j=0; j<ysize; j++) {
            for (i=0; i<xsize; i++) {
                T point = vp->point(xs+i, ys+j, zs+k);
                xp->point(i, j, k) = point;
                if      (point>xp->max) xp->max = point;
                else if (point<xp->min) xp->min = point; 
            }
        }
    }
    
    xp->rbound.xmin = vp->rbound.xmin + xs;
    xp->rbound.xmax = vp->rbound.xmin + xe;
    xp->rbound.ymin = vp->rbound.ymin + ys;
    xp->rbound.ymax = vp->rbound.ymin + ye;
    xp->rbound.zmin = vp->rbound.zmin + zs;
    xp->rbound.zmax = vp->rbound.zmin + ze;
    return xp;
}


/**
<code>template &lt;typename T&gt; int addPaint_MSGraph(MSGraph&lt;T&gt; xp, int x, int y, int mn, int mx, int add, int mode=8)</code>

追加式の 2Dペイント@n

xp の (x, y)座標から，輝度値 mn〜mx の範囲の点に addを加える．

@param  xp    グラフィックデータ構造体．
@param  x     塗りつぶしを始める点の X座標．
@param  y     塗りつぶしを始める点の Y座標．
@param  mn    塗りつぶされる輝度値の最小値
@param  mx    塗りつぶされる輝度値の最大値．
@param  add   加える輝度値．マイナスでも動作するが，作業領域に注意．
@param  mode  モード．8以上：平面上で 8近傍の塗りつぶし その他：平面上で 4近傍の塗りつぶし

@attention
輝度値に，addがプラスの場合はadd以上，または addがマイナスの場合は add+輝度値がプラスになるもの
があると誤作動する．作業領域として add〜 を使用する．
*/
template <typename T> int addPaint_MSGraph(MSGraph<T> xp, int x, int y, int mn, int mx, int add, int mode=8)
{
    int  i, k, cc, cx, st, ed, num=0;

    if (x<0 || x>=xp.xs || y<0 || y>=xp.ys) return 0;

    // 左端へ
    cc = (int)xp.point(x, y);
    while(x>0) {
        cx = (int)xp.point(x-1, y);
        if (cx>mx || cx<mn) break;
        cc = cx;
        x--; 
    }
    st = k = x;

    // 右方向へ塗りつぶし
    while(k<xp.xs) {
        cx = (int)xp.point(k, y);
        if (cx>mx || cx<mn) break;
        xp.point(k, y) += add;
        cc = cx;
        num++;
        k++;
    }
    ed = k - 1;

    // 上下ライン
    for (i=st; i<=ed; i++){ 
        cc = (int)xp.point(i, y) - add;
        
        // 1ライン上へ
        if (y-1>=0 && y-1<xp.ys){ 
            cx = (int)xp.point(i, y-1);
            if (cx<=mx && cx>=mn) {
                num += addPaint_MSGraph(xp, i, y-1, mn, mx, add, mode);
            }
            if (mode>=8) {   
                if (i-1>=0) {
                    cx = (int)xp.point(i-1, y-1);
                    if (cx<=mx && cx>=mn) {
                        num += addPaint_MSGraph(xp, i-1, y-1, mn, mx, add, mode);
                    }
                }
                if (i+1<xp.xs) {
                    cx = (int)xp.point(i+1, y-1);
                    if (cx<=mx && cx>=mn) {
                        num += addPaint_MSGraph(xp, i+1, y-1, mn, mx, add, mode);
                    }
                }
            }
        }

        // 1ライン下へ
        if (y+1>=0 && y+1<xp.ys){
            cx = (int)xp.point(i, y+1);
            if (cx<=mx && cx>=mn) {
                num += addPaint_MSGraph(xp, i, y+1, mn, mx, add, mode);
            }
            if (mode>=8) {  
                if (i-1>=0) {
                    cx = (int)xp.point(i-1, y+1);
                    if (cx<=mx && cx>=mn) {
                        num += addPaint_MSGraph(xp, i-1, y+1, mn, mx, add, mode);
                    }
                }
                if (i+1<xp.xs) {
                    cx = (int)xp.point(i+1, y+1);
                    if (cx<=mx && cx>=mn) {
                        num += addPaint_MSGraph(xp, i+1, y+1, mn, mx, add, mode);
                    }
                }
            }
        }
    }
    return num;
}


/**
<code>template &lt;typename T&gt; MSGraph&lt;T&gt;   Density_Mask(MSGraph&lt;T&gt; vp, double rate, int mode=8, int work_color=0)</code>

密度マスク

区画の中で縁に接して，かつ zeroでない画素の数を数え，全体の画素の
数に対して rate 以上の比率の場合，その画素パターンを返す．@n
rateに満たない場合は zero で埋められたパターンを返す．

@param  vp          画像データ
@param  rate        密度
@param  mode        モード． @b 8：8近傍の塗りつぶし． @b その他：4近傍の塗りつぶし 
@param  work_color  作業用輝度値

@return 処理結果の画像データ．state に縁に接する画素の数 (rate に満たない場合は 0) が入る．
@retval state<0  作業領域を確保できない (塗りつぶしの失敗を含む)．データは持たない．
*/
template <typename T> MSGraph<T>   Density_Mask(MSGraph<T> vp, double rate, int mode=8, int work_color=0)
{
    MSGraph<T> pp;
    int  ps = vp.xs*vp.ys;

    if (work_color==0) {
        if (vp.max==0 || vp.max==vp.zero) vp.get_minmax();
        work_color = vp.max + 1;
    }
    pp.mimicry(vp);
    if (pp.gp==NULL) {
        pp.state = JBXL_GRAPH_MEMORY_ERROR;
        return pp;
    }

    if ((int)(ps*rate+0.5)==ps) {
        int  eflg = OFF;
        for (int i=0; i<ps; i++) {
            if (vp.gp[i]==vp.zero) {
                pp.state = 0;
                eflg = ON;
                break;
            }
        }
        if (eflg==OFF) {
            for (int i=0; i<ps; i++) pp.gp[i] = vp.gp[i];
            pp.state = ps;
        }
        return pp;
    }

    MSGraph<T> xp;
    xp.set(vp.xs+2, vp.ys+2, 1, vp.zero, vp.base, vp.RZxy);
    if (xp.gp==NULL) {
        pp.free();
        pp.state = JBXL_GRAPH_MEMORY_ERROR;
        return pp;
    }
    xp.color = vp.color;

    for (int j=0; j<vp.ys; j++) {
        for (int i=0; i<vp.xs; i++) {
            xp.gp[(j+1)*xp.xs+i+1] = vp.gp[j*vp.xs+i];
        }
    }
    set_around_MSGraph(xp, xp.zero+1);
    if (MSGraph_Paint(xp, 0, 0, xp.zero+1, work_color-1, work_color, mode)<0) {     // 塗りつぶしに失敗した場合は中止
        xp.free();
        pp.free();
        pp.state = JBXL_GRAPH_MEMORY_ERROR;
        return pp;
    }

    int nn = 0;
    for (int j=0; j<vp.ys; j++) {
        for (int i=0; i<vp.xs; i++) {
            if (xp.gp[(j+1)*xp.xs+i+1]==work_color) {
                pp.gp[j*pp.xs+i] = vp.gp[j*vp.xs+i];
                nn++;
            }
        }
    }
    pp.state = nn;

    if ((int)(ps*rate+0.5)>nn) {
        pp.state = 0;
        pp.clear();
    }

    xp.free();
    return pp;
}


/**
<code>template &lt;typename T&gt; MSGraph&lt;T&gt;   Density_Filter(MSGraph&lt;T&gt; vp, int size, double rate, int mode=8, int work_color=0)</code>

密度フィルター @n
画像データの密度マスクを適用して返す．

@param  vp          画像データ
@param  size        マスクのサイズ
@param  rate        密度の閾値
@param  mode        近傍(4 or 8)
@param  work_color  作業用輝度値

@return 処理結果の画像データ
@retval state<0  作業領域を確保できない (Density_Mask() の失敗を含む)．データは持たない．
*/
template <typename T> MSGraph<T>   Density_Filter(MSGraph<T> vp, int size, double rate, int mode=8, int work_color=0)
{
    MSGraph<T> pp, xp, wp;
    int hsize = size/2;

    if (work_color==0) {
        if (vp.max==0 || vp.max==vp.zero) vp.get_minmax();
        work_color = vp.max + 1;
    }

    if (hsize==0) hsize = 1;
    size = hsize*2 + 1;
    pp.set(size, size, 1, vp.zero, vp.base);
    wp.mimicry(vp);
    if (pp.gp==NULL || wp.gp==NULL) {
        pp.free();
        wp.free();
        wp.state = JBXL_GRAPH_MEMORY_ERROR;
        return wp;
    }

    for (int j=hsize; j<vp.ys-hsize; j++) {
        for (int i=hsize; i<vp.xs-hsize; i++) {

            for (int m=-hsize; m<=hsize; m++) {
                int vx = (m+j)*vp.xs + i;
                int px = (m+hsize)*pp.xs + hsize;

                for (int n=-hsize; n<=hsize; n++) {
                    pp.gp[px+n] = vp.gp[vx+n];
                }
            }

            xp = Density_Mask<T>(pp, rate, mode, work_color);
            if (xp.state<0) {       // 作業領域を確保できない．結果が不正になるので中止する
                int err = xp.state;
                xp.free();
                pp.free();
                wp.free();
                wp.state = err;
                return wp;
            }

            if (xp.state!=0) {
                for (int m=-hsize; m<=hsize; m++) {
                    int wx = (m+j)*wp.xs + i;
                    int xx = (m+hsize)*xp.xs + hsize;

                    for (int n=-hsize; n<=hsize; n++) {
                        if (xp.gp[xx+n]!=vp.zero) {
                            wp.gp[wx+n] = xp.gp[xx+n];
                        }
                    }
                }
            }
            xp.free();
        }
    }

    pp.free();
    return wp;
}


/**
<code>template &lt;typename T&gt; void   delete_noise_MSGraph(MSGraph&lt;T&gt; vp, int size, int mode=8, int work_color=0)</code>

背景（vp.zero）に浮かぶ孤立ノイズを除去する．@n
-work_color〜-1, work_color〜 を作業領域として使用するので，この区間にデータがある場合は誤作動する．

@param  vp          対象の画像（2D）．内容を直接書き換える
@param  size        この面積（画素数）以下のオブジェクトをノイズとして除去する
@param  mode        8: 8近傍，4: 4近傍でつながりを調べる
@param  work_color  作業用の輝度値．0 の場合は 画像の最大値 + 1 を使う
*/
template <typename T> void   delete_noise_MSGraph(MSGraph<T> vp, int size, int mode=8, int work_color=0)
{
    int  i, j, k;
    int  num, ps ,pp;

    ps = vp.xs*vp.ys;
    if (work_color==0) {
        if (vp.max==0 || vp.max==vp.zero) vp.get_minmax();
        work_color = vp.max + 1;
    }

    for(j=0; j<vp.ys; j++) {
        pp = j*vp.xs;         
        for(i=0; i<vp.xs; i++) {                  
            if (vp.gp[i+pp]>vp.zero && vp.gp[i+pp]<work_color) {
                num = addPaint_MSGraph(vp, i, j, 1, work_color-1, work_color, mode);
                if (num<=size) {                    
                    int n = 0;
                    for (k=i+pp; k<ps; k++) {
                        if (vp.gp[k]>=work_color) {
                            vp.gp[k] = vp.zero;
                            n++;
                            if (n>=num) break;
                        }
                    }
                }
                else {
                    int n = 0;
                    for (k=i+pp; k<ps; k++) {
                        if (vp.gp[k]>=work_color) {
                            vp.gp[k] = -vp.gp[k];
                            n++;
                            if (n>=num) break;
                        }
                    }
                }
            }
        }
    }
   
    for (i=0; i<ps; i++) {
        if (vp.gp[i]<vp.zero) vp.gp[i] = - vp.gp[i] - work_color;
    }
}


}       // namespace


#endif

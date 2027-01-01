/**
@brief    2D/3D の画像への図形の描画，塗りつぶし，物体の切り出し，拡大・縮小，複写 (C 言語用)
@file
@version  3.0
@author   Fumi.Iseki (C)

直線，三角形，箱，円，球，円柱，円環を描画する．塗りつぶしには，走査線を使う方法と再帰を使う方法がある．
*/

#include "graph.h"
#include "jbxl_state.h"


/**
int   get_idat(WSGraph gd, int xx, int yy, int zz)

グラフィックデータ構造体 vpの任意の 1voxelの値(濃度)を返す．@n
座標の範囲チェックあり．Z軸の歪補整はなし．

@param  gd        操作対象となるグラフィックデータ構造体．
@param  xx,yy,zz  値を設定する xyz座標．

@return (xx,yy,zz)点の濃度(輝度値)．(xx,yy,zz)が座標の範囲外の場合は0を返す．
*/
int  get_idat(WSGraph gd, int xx, int yy, int zz)
{
    int  ret = 0;

    if (gd.gp!=NULL&&xx>=0&&yy>=0&&zz>=0&&xx<gd.xs&&yy<gd.ys&&zz<gd.zs) {
        ret = gd.gp[zz*gd.xs*gd.ys + yy*gd.xs + xx];
    }
    return  ret;
}


/**
int   get_wdat(WSGraph gd, double xx, double yy, double zz, IRBound rb)

グラフィックデータ構造体 vpの任意の 1voxelの値(濃度)を返す．@n
座標の範囲チェックあり．Z軸の歪補整あり(RZxy)．

@param  gd        操作対象となるグラフィックデータ構造体．
@param  xx,yy,zz  値を設定する xyz座標．
@param  rb        境界の底上げ値．rb.?min を基底値にする．

@return (xx,yy,zz)点の濃度(輝度値)．(xx,yy,zz)が座標の範囲外の場合は0を返す．
*/
int   get_wdat(WSGraph gd, double xx, double yy, double zz, IRBound rb)
{
    int  ix, iy, iz;
    int  ret = 0;

    if (chk_RZxy()) zz = zz*RZxy;  // (ex.  *0.4/2.0) 

    ix = (int)(xx+0.5) - rb.xmin;
    iy = (int)(yy+0.5) - rb.ymin;
    iz = (int)(zz+0.5) - rb.zmin;

    if (gd.gp!=NULL&&ix>=0&&ix<gd.xs&&iy>=0&&iy<gd.ys&&iz>=0&&iz<gd.zs){
        ret = gd.gp[iz*gd.xs*gd.ys + iy*gd.xs + ix];
    }
    return ret;
}


/**
int  get_bdat(BSGraph gd, int xx, int yy, int zz)

グラフィックデータ構造体 vpの任意の 1voxelの値(濃度)を返す．@n
座標の範囲チェックあり．Z軸の歪補整はなし．

@param  gd        操作対象となるグラフィックデータ構造体．
@param  xx,yy,zz  値を設定する xyz座標．

@return (xx,yy,zz)点の濃度(輝度値)．(xx,yy,zz)が座標の範囲外の場合は0を返す．
*/
int  get_bdat(BSGraph gd, int xx, int yy, int zz)
{
    int  ret = 0;

    if (gd.gp!=NULL&&xx>=0&&yy>=0&&zz>=0&&xx<gd.xs&&yy<gd.ys&&zz<gd.zs) {
        ret = (int)gd.gp[zz*gd.xs*gd.ys + yy*gd.xs + xx];
    }
    return  ret;
}


/**
void  set_idat(WSGraph gd, int ix, int iy, int iz, int cc)

グラフィックデータ構造体 gdの任意の 1voxelに値を設定する．@
座標の範囲チェックあり．Z軸の歪補整はなし．

@param  gd        操作対象となるグラフィックデータ構造体．
@param  ix,iy,iz  値を設定する xyz座標．
@param  cc        点(ix,iy,iz)に設定する点の値(濃度)．
*/
void  set_idat(WSGraph gd, int ix, int iy, int iz, int cc)
{
    if (gd.gp!=NULL&&ix>=0&&ix<gd.xs&&iy>=0&&iy<gd.ys&&iz>=0&&iz<gd.zs){
        gd.gp[iz*gd.xs*gd.ys + iy*gd.xs + ix] = cc;
    }
}


/**
void  set_wdat(WSGraph gd, double xx, double yy, double zz, int cc, IRBound rb)

グラフィックデータ構造体 gdの任意の 1voxelに値を設定する．@n
座標の範囲チェックあり．Z軸の歪補整あり(RZxy)．

@param  gd        操作対象となるグラフィックデータ構造体．
@param  xx,yy,zz  値を設定する xyz座標．
@param  cc        点(xx,yy,zz)に設定する点の値(濃度)．
@param  rb        境界の底上げ値．rb.?min を基底値にする．@n
                  rb.miscが @b OFの場合，(xx,yy,zz)に一番近い点に ccを設定する．@n
                  rb.miscが @b ONの場合，(xx,yy,zz)の周りの 格子点全てに ccを設定する．
*/
void  set_wdat(WSGraph gd, double xx, double yy, double zz, int cc, IRBound rb)
{
    int  i, j, k;
    int  x, y, z;
    int  ix, iy, iz;

    if (chk_RZxy()) zz = zz*RZxy;  // (ex.  *0.4/2.0) 

    if (rb.misc==OFF) {
        ix = (int)(xx+0.5) - rb.xmin;
        iy = (int)(yy+0.5) - rb.ymin;
        iz = (int)(zz+0.5) - rb.zmin;

        if (gd.gp!=NULL&&ix>=0&&ix<gd.xs&&iy>=0&&iy<gd.ys&&iz>=0&&iz<gd.zs){
            gd.gp[iz*gd.xs*gd.ys + iy*gd.xs + ix] = cc;
        }
    }
    else {
        x = (int)(xx) - rb.xmin;
        y = (int)(yy) - rb.ymin;
        z = (int)(zz) - rb.zmin;

        for (i=0; i<=1; i++) {
            for (j=0; j<=1; j++) {
                for (k=0; k<=1; k++) {
                    ix = i + x;
                    iy = j + y;
                    iz = k + z;
                    if (gd.gp!=NULL&&ix>=0&&ix<gd.xs&&iy>=0&&iy<gd.ys&&iz>=0&&iz<gd.zs){
                        gd.gp[iz*gd.xs*gd.ys + iy*gd.xs + ix] = cc;
                    }
                }
            }
        }
    }
    return;
}


/**
void  set_bdat(BSGraph gd, int ix, int iy, int iz, int cc)

グラフィックデータ構造体 gdの任意の 1voxelに値を設定する．@n
座標の範囲チェックあり．Z軸の歪補整はなし．

@param  gd          操作対象となるグラフィックデータ構造体．
@param  ix, iy, iz  値を設定する xyz座標．
@param  cc          点(ix,iy,iz)に設定する点の値(濃度)．
*/
void  set_bdat(BSGraph gd, int ix, int iy, int iz, int cc)
{
    if (gd.gp!=NULL&&ix>=0&&ix<gd.xs&&iy>=0&&iy<gd.ys&&iz>=0&&iz<gd.zs){
        gd.gp[iz*gd.xs*gd.ys + iy*gd.xs + ix] = cc;
    }
}


/**
void  local2world(WSGraph gd, WSGraph vp, vector ox, vector oz, vector ex, double* pcsf, double* psnf)

ロカール座標系のグラフィック vpをグローバル座標系のグラフィック gdに埋めこむ．

@param         gd    グローバル座標系のグラフィックデータ構造体．
@param         vp    ローカル座標系のグラフィックデータ構造体．
@param         ox    gdvpの原点の座標．
@param         oz    gdから見た vpの原点の座標．
@param         ex    gdから見た vpの座標の向き．
@param[in,out] pcsf  通常は cosφの値が入る．
                     sinθが0に近い場合は計算しないので，連続計算の場合は予め直前の cosφの値を入れて置く． 
@param[in,out] psnf  通常は sinφの値が入る．
                     sinθが0に近い場合は計算しないので，連続計算の場合は予め直前の sinφの値を入れて置く．
*/
void  local2world(WSGraph gd, WSGraph vp, vector ox, vector oz, vector ex, double* pcsf, double* psnf)
{
    int  x, y, z, cx, cy, cz;
    double px, py, pz, xx, yy, zz;
    double cst, snt, csf=0.0, snf=1.0;
    IRBound rb;

    if (pcsf!=NULL && psnf!=NULL) {
        csf = *pcsf;
        snf = *psnf;
    }

    if (vp.gp==NULL) return;

    rb.xmin = rb.ymin = rb.zmin = 0;
    rb.misc = ON;
    topola(ex, &cst, &snt, &csf, &snf);

    for(z=0; z<vp.zs; z++) {
        cz = z*vp.xs*vp.ys;
        for(y=0; y<vp.ys; y++) {
            cy = cz + y*vp.xs;
            for(x=0; x<vp.xs; x++) {
                cx = cy + x;
                if(vp.gp[cx]!=0) {
                    px = z - oz.z;
                    py = oz.x - x;
                    pz = oz.y - y;
                    xx = px*snt*csf - py*snf - pz*cst*csf + ox.x;
                    yy = px*snt*snf + py*csf - pz*cst*snf + ox.y;
                    zz = px*cst              + pz*snt     + ox.z;
                    set_wdat(gd, xx, yy, zz, vp.gp[cx], rb);
                }
            }
        }
    }

    if (pcsf!=NULL && psnf!=NULL) {
        *pcsf = csf;
        *psnf = snf;
    }
}


/// 塗りつぶし用の作業スタック (区間 l〜r, 行 y, スライス z)
typedef struct {
    int  l, r, y, z;
} PaintSpan;

typedef struct {
    PaintSpan* span;
    size_t     num;
    size_t     size;
} PaintStack;


static int  paint_push(PaintStack* st, int l, int r, int y, int z)
{
    if (st->num==st->size) {
        size_t size = st->size==0 ? 256 : st->size*2;
        if (size>SIZE_MAX/sizeof(PaintSpan)) return FALSE;
        PaintSpan* span = (PaintSpan*)realloc(st->span, size*sizeof(PaintSpan));
        if (span==NULL) return FALSE;
        st->span = span;
        st->size = size;
    }
    st->span[st->num].l = l;
    st->span[st->num].r = r;
    st->span[st->num].y = y;
    st->span[st->num].z = z;
    st->num++;
    return TRUE;
}


/// 画素 idx が塗る対象 (mn〜mx の範囲内で，まだ印が無い) か．
static int  paint_target(const sWord* gp, const uByte* mark, size_t idx, int mn, int mx)
{
    return gp[idx]>=mn && gp[idx]<=mx && !(mark[idx>>3] & (1<<(idx&7)));
}


/// vp の (x,y,z) から始めて，mn〜mx の画素を c で塗る．zs 枚のスライスを対象とする．
/// スライス内は 4近傍 (conn8 なら 8近傍)，スライス間は z方向に隣接する画素をつなぐ．
/// 再帰を使わず，走査線単位に処理する．まず塗る区間を全て求めてから塗るので，
/// 作業領域が確保できない場合は画像を変更せずに JBXL_GRAPH_MEMORY_ERROR を返す．
/// 始点が mn〜mx の範囲外なら何もしない．呼び出し側で引数を確認すること．
static int  paint_region(WSGraph vp, int x, int y, int z, int zs, int mn, int mx, int c, int conn8)
{
    PaintStack st   = {NULL, 0, 0};     // 調べる区間の候補
    PaintStack done = {NULL, 0, 0};     // 塗る区間
    int    i, n, ok;
    int    xs = vp.xs, ys = vp.ys;
    size_t ps = (size_t)vp.xs*vp.ys;

    if (ps>(SIZE_MAX-7)/(size_t)zs) return JBXL_GRAPH_MEMORY_ERROR;
    uByte* mark = (uByte*)calloc(1, (ps*zs+7)/8);       // 塗る画素の印
    if (mark==NULL) return JBXL_GRAPH_MEMORY_ERROR;

    ok = paint_push(&st, x, x, y, z);
    while (ok && st.num>0) {
        PaintSpan s = st.span[--st.num];
        size_t base = (size_t)s.z*ps + (size_t)s.y*xs;
        if (!paint_target(vp.gp, mark, base+s.l, mn, mx)) continue;

        int l = s.l, r = s.l;
        while (l>0    && paint_target(vp.gp, mark, base+l-1, mn, mx)) l--;
        while (r<xs-1 && paint_target(vp.gp, mark, base+r+1, mn, mx)) r++;
        for (i=l; i<=r; i++) mark[(base+i)>>3] |= (uByte)(1<<((base+i)&7));
        ok = paint_push(&done, l, r, s.y, s.z);

        // 上下の行と前後のスライスで，塗る対象となる区間の先頭を積む．
        for (n=0; n<4 && ok; n++) {
            int ny = s.y, nz = s.z, d = 0;
            if      (n==0) { ny = s.y - 1; d = conn8; }
            else if (n==1) { ny = s.y + 1; d = conn8; }
            else if (n==2) nz = s.z - 1;
            else           nz = s.z + 1;
            if (ny<0 || ny>=ys || nz<0 || nz>=zs) continue;

            size_t nbase = (size_t)nz*ps + (size_t)ny*xs;
            int lo = Max(l-d, 0);
            int hi = Min(r+d, xs-1);
            for (i=lo; i<=hi && ok; i++) {
                int in   = paint_target(vp.gp, mark, nbase+i, mn, mx);
                int prev = i>lo && paint_target(vp.gp, mark, nbase+i-1, mn, mx);
                if (in && !prev) ok = paint_push(&st, i, i, ny, nz);
            }
        }
    }

    if (ok) {
        for (size_t k=0; k<done.num; k++) {
            sWord* row = vp.gp + (size_t)done.span[k].z*ps + (size_t)done.span[k].y*xs;
            for (i=done.span[k].l; i<=done.span[k].r; i++) row[i] = (sWord)c;
        }
    }
    free(st.span);
    free(done.span);
    free(mark);
    return ok ? JBXL_NORMAL : JBXL_GRAPH_MEMORY_ERROR;
}


/**
int  paint_scanline(WSGraph vp, int x, int y, int mn, int mx, int c, int m)

2Dグラフィックの塗りつぶし．@n
2Dグラフィック vpの点(x,y)から始めて, mn〜mx の輝度値を c で塗りつぶす．

@param  vp  グラフィックデータ構造体．
@param  x   塗りつぶしを始める点の x座標．
@param  y   塗りつぶしを始める点の y座標．
@param  mn  塗りつぶされる輝度値の最小値
@param  mx  塗りつぶされる輝度値の最大値．
@param  c   塗りつぶしの輝度値．
@param  m   モード @n 
            @b 8, -8: 8近傍の塗りつぶし @n
            @b その他: 4近傍の塗りつぶし 

@retval JBXL_NORMAL             正常終了 (始点の輝度値が mn〜mx の範囲外で，何も塗らなかった場合を含む)．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR (x,y) が範囲外，または c (sWord に変換した値) が mn〜mx の範囲内．
@retval JBXL_GRAPH_MEMORY_ERROR 作業領域を確保できない．画像は変更されない．

対象は先頭の 2D スライス．再帰は使わない．
*/
int  paint_scanline(WSGraph vp, int x, int y, int mn, int mx, int c, int m)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if ((sWord)c<=mx && (sWord)c>=mn) {
        fprintf(stderr,"PAINT: c = %d. Not be %d< c <%d\n\n",c,mn,mx); 
        return JBXL_GRAPH_IVDARG_ERROR;
    }
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys) return JBXL_GRAPH_IVDARG_ERROR;

    return paint_region(vp, x, y, 0, 1, mn, mx, c, Xabs(m)==8);
}


/**
従来の公開関数は走査線方式を使用する．

@param  vp  対象の画像．vp.gp の内容を直接書き換える
@param  x   塗りつぶしを始める点の x座標
@param  y   塗りつぶしを始める点の y座標
@param  mn  塗りつぶされる輝度値の最小値
@param  mx  塗りつぶされる輝度値の最大値
@param  c   塗りつぶしの輝度値．mn～mx の範囲外であること
@param  m   8 または -8: 8近傍の塗りつぶし，その他: 4近傍の塗りつぶし
@return paint_scanline() の戻り値（JBXL_NORMAL または負のエラー番号）
*/
int  paint(WSGraph vp, int x, int y, int mn, int mx, int c, int m)
{
    return paint_scanline(vp, x, y, mn, mx, c, m);
}


static int paint_recursive_visit(WSGraph* vp, int x, int y, int z, int zs,
                                  int mn, int mx, sWord color, int conn8, size_t remaining)
{
    if (x<0 || x>=vp->xs || y<0 || y>=vp->ys || z<0 || z>=zs) return 0;
    sWord* pixel = &vp->gp[((size_t)z*vp->ys+y)*vp->xs+x];
    if (*pixel<mn || *pixel>mx) return 0;

    if (remaining==0) return JBXL_GRAPH_MEMORY_ERROR;
    *pixel = color;
    for (int dy=-1; dy<=1; dy++) {
        for (int dx=-1; dx<=1; dx++) {
            if (dx==0 && dy==0) continue;
            if (!conn8 && dx!=0 && dy!=0) continue;
            int rc = paint_recursive_visit(vp, x+dx, y+dy, z, zs, mn, mx, color, conn8, remaining-1);
            if (rc<0) return rc;
        }
    }
    int rc = paint_recursive_visit(vp, x, y, z-1, zs, mn, mx, color, conn8, remaining-1);
    if (rc<0) return rc;
    return paint_recursive_visit(vp, x, y, z+1, zs, mn, mx, color, conn8, remaining-1);
}


/**
再帰の学習用に先頭の 2D スライスを塗りつぶす．近傍の指定は paint_scanline() と同じ．
画素ごとに関数を呼ぶため，走査線方式より時間がかかる場合がある．
大きな領域では再帰でスタックを使い切るおそれがあるため，先頭スライスの縦または横が
JBXL_PAINT_RECURSIVE_MAX_SIDE（既定 1024）を超える場合は変更せずに拒否する．
既定の上限内でも，実行するスレッドに十分なスタックを確保すること．

@param  vp  対象の画像．vp.gp の内容を直接書き換える
@param  x   塗りつぶしを始める点の x座標
@param  y   塗りつぶしを始める点の y座標
@param  mn  塗りつぶされる輝度値の最小値
@param  mx  塗りつぶされる輝度値の最大値
@param  c   塗りつぶしの輝度値．mn～mx の範囲外であること
@param  m   8 または -8: 8近傍の塗りつぶし，その他: 4近傍の塗りつぶし
@retval JBXL_NORMAL 正常終了（塗る画素がない場合を含む）．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR 画像サイズ，始点，または塗りつぶしの輝度値が無効．
*/
int  paint_recursive(WSGraph vp, int x, int y, int mn, int mx, int c, int m)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (vp.xs<=0 || vp.ys<=0 ||
        vp.xs>JBXL_PAINT_RECURSIVE_MAX_SIDE || vp.ys>JBXL_PAINT_RECURSIVE_MAX_SIDE) return JBXL_GRAPH_IVDARG_ERROR;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys) return JBXL_GRAPH_IVDARG_ERROR;
    sWord color = (sWord)c;
    if (color>=mn && color<=mx) return JBXL_GRAPH_IVDARG_ERROR;

    return paint_recursive_visit(&vp, x, y, 0, 1, mn, mx, color, m==8 || m==-8, SIZE_MAX);
}


/**
再帰の学習用に 3D 領域を塗りつぶす．スライス内は 4近傍または 8近傍，
スライス間は同じ (x,y) の画素をつなぐ．走査線方式より時間とスタックを要する場合がある．
各 XY 平面の縦と横はそれぞれ JBXL_PAINT3D_RECURSIVE_MAX_SIDE（既定 512）まで．
Z 方向の寸法には固有の上限を設けない．再帰深さが JBXL_PAINT3D_RECURSIVE_MAX_DEPTH
（既定 4096）を超えると JBXL_GRAPH_MEMORY_ERROR で打ち切る．この場合，塗った部分は残る．
深さの上限内でも実行スレッドに十分なスタックが必要．

@param  vp  対象の画像．vp.gp の内容を直接書き換える
@param  x   塗りつぶしを始める点の x座標
@param  y   塗りつぶしを始める点の y座標
@param  z   塗りつぶしを始める点の z座標
@param  mn  塗りつぶされる輝度値の最小値
@param  mx  塗りつぶされる輝度値の最大値
@param  c   塗りつぶしの輝度値．mn～mx の範囲外であること
@param  m   8 または -8: 8近傍の塗りつぶし，その他: 4近傍の塗りつぶし
@return JBXL_NORMAL または負のエラーコード．
*/
int  paint3d_recursive(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    int zs = Max(vp.zs, 1);
    if (vp.xs<=0 || vp.ys<=0 ||
        vp.xs>JBXL_PAINT3D_RECURSIVE_MAX_SIDE || vp.ys>JBXL_PAINT3D_RECURSIVE_MAX_SIDE) return JBXL_GRAPH_IVDARG_ERROR;
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys || z<0 || z>=zs) return JBXL_GRAPH_IVDARG_ERROR;
    if ((size_t)vp.xs>SIZE_MAX/sizeof(sWord)/zs/vp.ys) return JBXL_GRAPH_IVDARG_ERROR;
    sWord color = (sWord)c;
    if (color>=mn && color<=mx) return JBXL_GRAPH_IVDARG_ERROR;

    return paint_recursive_visit(&vp, x, y, z, zs, mn, mx, color, m==8 || m==-8,
                                 JBXL_PAINT3D_RECURSIVE_MAX_DEPTH);
}


/**
int  paint3d_scanline(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)

3Dグラフィックの塗りつぶし．@n
3Dグラフィック vpの点(x,y,z)から始めて, mn〜mx の輝度値を c で塗りつぶす．

@param  vp     グラフィックデータ構造体．
@param  x,y,z  塗りつぶしを始める点の座標．
@param  mn     塗りつぶされる輝度値の最小値
@param  mx     塗りつぶされる輝度値の最大値．
@param  c      塗りつぶしの輝度値．
@param  m      モード． @n
               @b +-8: スライス内は 8近傍の塗りつぶし @n
               @b その他: スライス内は 4近傍の塗りつぶし

@retval JBXL_NORMAL             正常終了 (始点の輝度値が mn〜mx の範囲外で，何も塗らなかった場合を含む)．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR (x,y,z) が範囲外，または c (sWord に変換した値) が mn〜mx の範囲内．
@retval JBXL_GRAPH_MEMORY_ERROR 作業領域を確保できない．画像は変更されない．

スライス間は z方向に隣接する画素をつなぐ．再帰も作業用の輝度値も使わない．
*/
int  paint3d_scanline(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)
{
    int zs = Max(vp.zs, 1);

    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if ((sWord)c<=mx && (sWord)c>=mn) {
        fprintf(stderr,"PAINT3D: c = %d. Not be %d< c <%d\n\n",c,mn,mx); 
        return JBXL_GRAPH_IVDARG_ERROR;
    }
    if (x<0 || x>=vp.xs || y<0 || y>=vp.ys || z<0 || z>=zs) return JBXL_GRAPH_IVDARG_ERROR;

    return paint_region(vp, x, y, z, zs, mn, mx, c, Xabs(m)==8);
}


/**
従来の公開関数は走査線方式を使用する．

@param  vp  対象の画像．vp.gp の内容を直接書き換える
@param  x   塗りつぶしを始める点の x座標
@param  y   塗りつぶしを始める点の y座標
@param  z   塗りつぶしを始める点の z座標
@param  mn  塗りつぶされる輝度値の最小値
@param  mx  塗りつぶされる輝度値の最大値
@param  c   塗りつぶしの輝度値．mn～mx の範囲外であること
@param  m   8 または -8: 8近傍の塗りつぶし，その他: 4近傍の塗りつぶし
@return paint3d_scanline() の戻り値（JBXL_NORMAL または負のエラー番号）
*/
int  paint3d(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)
{
    return paint3d_scanline(vp, x, y, z, mn, mx, c, m);
}


/**
int  _paint_3d(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)

paint3d() と同じ．互換性のために残している．
*/
int  _paint_3d(WSGraph vp, int x, int y, int z, int mn, int mx, int c, int m)
{
    return paint3d(vp, x, y, z, mn, mx, c, m);
}


/**
void  bline(BSGraph vp, int x1, int y1, int x2, int y2, int cc)

2Dのラインの描画．@n
点(x1,y1)から点(x2,y2)へ濃度 ccの線を引く．

@param  vp      操作対象となるグラフィックデータ構造体．
@param  x1, y1  線の始点の座標．
@param  x2, y2  線の終点の座標．
@param  cc      線の濃度．

@par 使用例
@code
line(vp, 100, 200, 300, 300, 200);   // (100,200)から(300,300)へ濃度 200の線を引く 
@endcode
*/
void  bline(BSGraph vp, int x1, int y1, int x2, int y2, int cc)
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
            set_bdat(vp, x1, y1, 0, cc);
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
            set_bdat(vp, x1, y1, 0, cc);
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
void  line(WSGraph vp, int x1, int y1, int x2, int y2, int cc)

2Dのラインの描画．@n
点(x1,y1)から点(x2,y2)へ濃度 ccの線を引く．

@param  vp     操作対象となるグラフィックデータ構造体．
@param  x1,y1  線の始点の座標．
@param  x2,y2  線の終点の座標．
@param  cc     線の濃度．

@par 使用例
@code
line(vp, 100, 200, 300, 300, 200);   // (100,200)から(300,300)へ濃度 200の線を引く 
@endcode
*/
void  line(WSGraph vp, int x1, int y1, int x2, int y2, int cc)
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
            set_idat(vp, x1, y1, 0, cc);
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
            set_idat(vp, x1, y1, 0, cc);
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
void triangle(WSGraph vp, int x1, int y1, int x2, int y2, int x3, int y3, int cc, int mode) 

2Dの三角形の描画．@n
点(x1,y1),(x2,y2),(x3,y3)の三点を頂点とした三角形を描く．@n
線の濃度は cc． modeが 1以上なら，三角形の内部を塗りつぶす．

@param  vp                       操作対象となるグラフィックデータ構造体．
@param  (x1,y1),(x2,y2),(x3,y3)  三角形の頂点の座標．
@param  cc                       線の濃度．
@param  mode                     @b ON なら三角形の内部の0〜ccをccで塗りつぶす．

@par 使用例
@code
// (100,100),(100,200),(200,100)を頂点とした三角形(直角三角形)を描き，内部を塗りつぶす 
triangle(vp, 100, 100, 100, 200, 200, 100, 1000, ON); 
@endcode
*/
void triangle(WSGraph vp, int x1, int y1, int x2, int y2, int x3, int y3, int cc, int mode) 
{
    line(vp, x1, y1, x2, y2, cc);
    line(vp, x2, y2, x3, y3, cc);
    line(vp, x3, y3, x1, y1, cc);

    if (mode==ON) {
        int i, j, minx, miny, maxx, maxy;
        minx = maxx = x1;
        miny = maxy = y1;
        minx = Min(x2, minx);
        minx = Min(x3, minx);
        miny = Min(y2, miny);
        miny = Min(y3, miny);
        maxx = Max(x2, maxx);
        maxx = Max(x3, maxx);
        maxy = Max(y2, maxy);
        maxy = Max(y3, maxy);

        // 画像の範囲内だけを塗る
        minx = Max(minx, 0);
        miny = Max(miny, 0);
        maxx = Min(maxx, vp.xs-1);
        maxy = Min(maxy, vp.ys-1);
        if (vp.gp==NULL) return;

        for (j=miny; j<=maxy; j++) {
            for (i=minx; i<=maxx; i++) {
                if (isinctri(x1, y1, x2, y2, x3, y3, i, j)) Px(vp, i, j) = cc;
            }
        }
    }
    return;
}


/**
int  isinctri(int x1, int y1, int x2, int y2, int x3, int y3, int xx, int yy)

点(xx, yy) が三角形の中に含まれているか判定する

@param  x1  頂点1 の x座標
@param  y1  頂点1 の y座標
@param  x2  頂点2 の x座標
@param  y2  頂点2 の y座標
@param  x3  頂点3 の x座標
@param  y3  頂点3 の y座標
@param  xx  調べる点の x座標
@param  yy  調べる点の y座標
@retval TRUE   (xx,yy) は三角形 (x1,y1)-(x2,y2)-(x3,y3)の内部にある．
@retval FALSE  (xx,yy) は三角形 (x1,y1)-(x2,y2)-(x3,y3)の内部にない．
*/
int  isinctri(int x1, int y1, int x2, int y2, int x3, int y3, int xx, int yy)
{
    int cx, cy;

    cx = (x1 + x2 + x3)/3;
    cy = (y1 + y2 + y3)/3;

    if (isCrossLine(x1, y1, x2, y2, xx, yy, cx, cy)<0) return FALSE;
    if (isCrossLine(x1, y1, x3, y3, xx, yy, cx, cy)<0) return FALSE;
    if (isCrossLine(x2, y2, x3, y3, xx, yy, cx, cy)<0) return FALSE;
    return TRUE;
}


/**
int  box(WSGraph vp, int x1, int y1, int x2, int y2, int cc, int mode) 

点(x1,y1)-(x2,y2)を対角とした四角形を描く．線の濃度は cc．@n
modeが 1以上なら，四角形の内部を塗りつぶす．

@param  vp               操作対象となるグラフィックデータ構造体．
@param  (x1,y1)-(x2,y2)  四角形の対角の座標．
@param  cc               線の濃度．
@param  mode             @b ON なら四角形の内部の 0〜cc-1 を ccで塗りつぶす．

@retval JBXL_NORMAL  正常終了．中心が画像の外にある場合は塗りつぶさない．
@retval その他       塗りつぶしのエラー (paint() の戻り値)．枠は描画済み．

@par 使用例
@code
box(vp, 100, 100, 200, 200, 1000, 0);   // (100,100),(200,200)を対角とした四角形を描く 
@endcode
*/
int  box(WSGraph vp, int x1, int y1, int x2, int y2, int cc, int mode) 
{
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;

    line(vp, x1, y1, x2, y1, cc);
    line(vp, x2, y1, x2, y2, cc);
    line(vp, x2, y2, x1, y2, cc);
    line(vp, x1, y2, x1, y1, cc);

    if (mode==ON) {
        int cx = (int)(((long long)x1+x2)/2);
        int cy = (int)(((long long)y1+y2)/2);
        if (cx>=0 && cx<vp.xs && cy>=0 && cy<vp.ys) return paint(vp, cx, cy, 0, cc-1, cc, 4); 
    }
    return JBXL_NORMAL;
}


/**
void  bline3d(BSGraph gd, int x1, int y1, int z1, int x2, int y2, int z2, int cc)

3Dのラインの描画．点(x1,y1,z1)から点(x2,y2,z2)へ濃度 ccの線を引く．

@param  gd          操作対象となるグラフィックデータ構造体．
@param  x1, y1, z1  線の始点の座標．
@param  x2, y2, z2  線の終点の座標．
@param  cc          線の濃度．
*/
void  bline3d(BSGraph gd, int x1, int y1, int z1, int x2, int y2, int z2, int cc)
{
    int  i;
    int  xx, yy, zz, dx, dy, dz;
    int  ux=1, uy=1, uz=1;
    int  sx=0, sy=0, sz=0;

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

    set_bdat(gd, xx, yy, zz, cc);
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
            set_bdat(gd, xx, yy, zz, cc);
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
            set_bdat(gd, xx, yy, zz, cc);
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
            set_bdat(gd, xx, yy, zz, cc);
        }
    }
}


/**
void  line3d(WSGraph gd, int x1, int y1, int z1, int x2, int y2, int z2, int cc)

3Dのラインの描画．点(x1,y1,z1)から点(x2,y2,z2)へ濃度 ccの線を引く．

@param  gd          操作対象となるグラフィックデータ構造体．
@param  x1, y1, z1  線の始点の座標．
@param  x2, y2, z2  線の終点の座標．
@param  cc          線の濃度．
*/
void  line3d(WSGraph gd, int x1, int y1, int z1, int x2, int y2, int z2, int cc)
{
    int  i;
    int  xx, yy, zz, dx, dy, dz;
    int  ux=1, uy=1, uz=1;
    int  sx=0, sy=0, sz=0;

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

    set_idat(gd, xx, yy, zz, cc);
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
            set_idat(gd, xx, yy, zz, cc);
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
            set_idat(gd, xx, yy, zz, cc);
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
            set_idat(gd, xx, yy, zz, cc);
        }
    }
}


/**
int  circle(WSGraph gd, int x, int y, int r, int cc, int mode)

2Dの円の描画．点(x,y)を中心に半径rで濃度 ccの円を書く．

@param  gd    操作対象となるグラフィックデータ構造体．
@param  x, y  円の中心の座標．
@param  r     円の半径．
@param  cc    線の濃度．
@param  mode  @b ON なら円の内部の 0〜cc-1 を ccで塗りつぶす．

@retval JBXL_NORMAL             正常終了．r==0 なら何も描かない．中心が画像の外にある場合は塗りつぶさない．
@retval JBXL_GRAPH_NODATA_ERROR gd.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR r が負．
@retval JBXL_GRAPH_MEMORY_ERROR メモリエラー．
@retval その他                  塗りつぶしのエラー (paint() の戻り値)．円周は描画済み．

画像の範囲外の部分は描画しない．
*/
int  circle(WSGraph gd, int x, int y, int r, int cc, int mode)
{
    double yy, dy, dt;
    int i, nn;
    int ix, iy, ux=1;
    int *px, *py;

    if (gd.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (r<0) return JBXL_GRAPH_IVDARG_ERROR;
    if (r==0) return JBXL_NORMAL;
    if (r>INT_MAX/2) return JBXL_GRAPH_IVDARG_ERROR;

    px = (int*)malloc(sizeof(int)*((size_t)r+1));
    py = (int*)malloc(sizeof(int)*((size_t)r+1));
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

    set_idat(gd, x+ix, y+iy, 0, cc);
    while(iy>=ix && nn<r) {
        ix = ix + ux;
        dt = -ux/yy;
        dy = ix*dt;
        yy = yy + dy;
        iy = (int)yy;

        set_idat(gd, x+ix, y+iy, 0, cc);
        nn++;
        px[nn] = ix;
        py[nn] = iy;
    }

    for (i=0; i<=nn; i++) {
        ix = py[nn-i];
        iy = px[nn-i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = py[i];
        iy = -px[i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = px[nn-i];
        iy = -py[nn-i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = -px[i];
        iy = -py[i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = -py[nn-i];
        iy = -px[nn-i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = -py[i];
        iy = px[i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    for (i=0; i<=nn; i++) {
        ix = -px[nn-i];
        iy = py[nn-i];
        set_idat(gd, x+ix, y+iy, 0, cc);
    }

    free(px);
    free(py);

    if (mode==ON && x>=0 && x<gd.xs && y>=0 && y<gd.ys) return paint(gd, x, y, 0, cc-1, cc, 4);
    return JBXL_NORMAL;
}


/**
int  circle3d(WSGraph vp, vector ox, vector ex, int rr, int cc, int mode)

3D的な円の描画．

@param  gd    操作対象となるグラフィックデータ構造体．
@param  ox    円の中心の座標ベクトル．
@param  ex    円の中心の法線ベクトル．
@param  rr    円の半径．
@param  cc    線の濃度．
@param  mode  @b ON なら円の内部の 0〜cc-1 を ccで塗りつぶす．

@retval JBXL_NORMAL 正常終了．
@retval その他      エラー (gd.gp が NULL，作業領域の確保や circle() の失敗)．この場合 gd は変更されない．
*/
int  circle3d(WSGraph gd, vector ox, vector ex, int rr, int cc, int mode)
{
    vector   oz;
    WSGraph  vp;

    if (gd.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (rr<0 || rr>(INT_MAX-3)/2) return JBXL_GRAPH_IVDARG_ERROR;
    vp = make_WSGraph(2*rr+3, 2*rr+3, 1);
    if (vp.gp==NULL) return vp.state;
    int ret = circle(vp, rr+1, rr+1, rr, cc, mode);
    if (ret!=JBXL_NORMAL) {
        free(vp.gp);
        return ret;
    }

    oz = set_vector((vp.xs-1)/2., (vp.ys-1)/2., 0.0);
    ex = unit_vector(ex);
    local2world(gd, vp, ox, oz, ex, NULL, NULL);

    free(vp.gp);
    return JBXL_NORMAL;
}


/**
int  pool(WSGraph gd, vector a, vector b, int rr, int cc)

3D的な円柱の描画．中身はccで塗りつぶされる．

@param  gd  操作対象となるグラフィックデータ構造体．
@param  a   円柱の一方の底面の円の中心の座標ベクトル．
@param  b   円柱のもう一方の底面の円の中心の座標ベクトル．
@param  rr  円柱の半径．
@param  cc  線と塗りつぶしの濃度．

@retval JBXL_NORMAL 正常終了．
@retval その他      エラー (gd.gp が NULL，作業領域の確保や circle() の失敗)．この場合 gd は変更されない．
*/
int  pool(WSGraph gd, vector a, vector b, int rr, int cc)
{
    int  i, ll, ret = JBXL_NORMAL;
    vector  ox, oz, ev;
    WSGraph vp, px;

    if (gd.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (rr<0 || rr>(INT_MAX-3)/2) return JBXL_GRAPH_IVDARG_ERROR;
    ox = sub_vector(b, a);
    ll = (int)(ox.n + 0.5);
    vp = px = make_WSGraph(2*rr+3, 2*rr+3, ll);
    if (vp.gp==NULL) return vp.state;

    for (i=0; i<vp.zs && ret==JBXL_NORMAL; i++) {
        px.gp = &(vp.gp[(size_t)i*vp.xs*vp.ys]);
        ret = circle(px, rr+1, rr+1, rr, cc, ON);
    }
    
    if (ret==JBXL_NORMAL) {
        oz = set_vector((vp.xs-1)/2., (vp.ys-1)/2., 0.);
        ev = unit_vector(ox);
        local2world(gd, vp, a, oz, ev, NULL, NULL);
    }
    free(vp.gp);
    return ret;
}


/**
int  torus(WSGraph gd, vector ox, vector ex, int rr, int ra, int cc)

3D的なトーラスの描画．中身はccで塗りつぶされる．

@param  gd  操作対象となるグラフィックデータ構造体．
@param  ox  トーラスの中心の座標ベクトル．
@param  ex  トーラスの中心の法線ベクトル．
@param  rr  トーラスの半径(トーラスの中心から断面の円の中心まで)．
@param  ra  トーラスの断面の円の半径
@param  cc  線と塗りつぶしの濃度．

@retval JBXL_NORMAL 正常終了．
@retval その他      エラー (gd.gp が NULL，作業領域の確保や circle3d() の失敗)．この場合 gd は変更されない．
*/
int  torus(WSGraph gd, vector ox, vector ex, int rr, int ra, int cc)
{
    int  i, nn, ret = JBXL_NORMAL;
    double  dt, th, xx, yy, zz, sn, cs;
    WSGraph vp;
    vector  ve, vo, vz;

    if (gd.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (rr<0 || ra<0 || rr>(INT_MAX-3)/2-ra) return JBXL_GRAPH_IVDARG_ERROR;
    vp = make_WSGraph(2*(rr+ra)+3, 2*(rr+ra)+3, 2*ra+3);
    if (vp.gp==NULL) return vp.state;
    nn = (int)(2*PI*(rr+ra)*2);
    dt = 2.0*PI/Max(nn, 1);

    zz = (vp.zs-1)/2.;
    for (i=0; i<nn && ret==JBXL_NORMAL; i++) {
        th = dt*i;
        sn = sin(th);
        cs = cos(th);
        xx = (vp.xs-1)/2. + rr*cs;
        yy = (vp.ys-1)/2. - rr*sn;
        vo = set_vector(xx, yy, zz);
        ve = set_vector(sn, cs, 0.0);
        ret = circle3d(vp, vo, ve, ra, cc, ON);
    }

    if (ret==JBXL_NORMAL) {
        vz = set_vector((vp.xs-1)/2., (vp.ys-1)/2., (vp.zs-1)/2.);
        ex = unit_vector(ex);
        local2world(gd, vp, ox, vz, ex, NULL, NULL);
    }
    free(vp.gp);
    return ret;
}


/**
int  sphere(WSGraph vp, vector a, int r, int cc, int mode)

球の描画．
 
@param  vp    操作対象となるグラフィックデータ構造体．
@param  a     球の中心の座標ベクトル．
@param  r     球の半径．
@param  cc    線と塗りつぶしの濃度(mode=1のとき)
@param  mode  モード．@n
              @b  1: 円を重ねて球を作る．中身はccで塗りつぶされる．@n
              @b -1: 極座標で球を作る．vpとの境界に壁を作る．@n
              @b それ以外: 極座標で球を作る．

@retval JBXL_NORMAL             正常終了．
@retval JBXL_GRAPH_NODATA_ERROR vp.gp が NULL．
@retval JBXL_GRAPH_IVDARG_ERROR r が負．
@retval その他                  mode=1 での circle() のエラー．それまでのスライスは描画済み．
*/
int  sphere(WSGraph vp, vector a, int r, int cc, int mode)
{
    int i, j, k, rx, nn, s = 1;
    double th, fi, cs, sn, cf, sf, dt;
    double xx, yy, zz, zc;
    WSGraph xp;
    IRBound rb;
 
    memset(&xp, 0, sizeof(WSGraph));
    if (vp.gp==NULL) return JBXL_GRAPH_NODATA_ERROR;
    if (r<0) return JBXL_GRAPH_IVDARG_ERROR;

    if (mode==1) {
        xp.xs = vp.xs;
        xp.ys = vp.ys;
        xp.zs = 1;

        for (k=(int)(a.z-r+0.5); k<=(int)(a.z+r+0.5); k++) {
            if (k>=0 && k<vp.zs) {
                double dd = (double)r*r - (a.z-k)*(a.z-k);
                if (dd<0.0) continue;
                xp.gp = &vp.gp[(size_t)k*vp.xs*vp.ys];
                rx = (int)(sqrt(dd)+0.5);
                int ret = circle(xp, (int)a.x, (int)a.y, rx, cc, ON);
                if (ret!=JBXL_NORMAL) return ret;
            }
        }   
    }
    else {
        rb.xmin = rb.ymin = rb.zmin = 0;
        rb.misc = OFF;

        nn = Max((int)(2*PI*r + 0.5)*2, 1);
        dt = PI/nn;
        for (i=0; i<=nn; i++) {
            th = dt*i;
            sn = sin(th);
            cs = cos(th);
            zz = r*cs + a.z;
            zc = zz*RZxy;
            if (mode==-1) {
                if (zc<s)        zz = s/RZxy;
                if (zc>vp.zs-s-1) zz = (vp.zs-s-1)/RZxy;
            }
            for (j=0; j<=2*nn; j++) {
                fi = dt*j;
                cf = cos(fi);
                sf = sin(fi);
                xx = r*sn*cf + a.x;
                yy = r*sn*sf + a.y;
                if (mode==-1) {
                    if (xx<s)         xx = (double)s;
                    if (yy<s)         yy = (double)s;
                    if (xx>vp.xs-s-1) xx = (double)(vp.xs-s-1);
                    if (yy>vp.ys-s-1) yy = (double)(vp.ys-s-1);
                }
                set_wdat(vp, xx, yy, zz, cc, rb);
            }
        }
    }
    return JBXL_NORMAL;
}


/**
WSGraph  x_reverse_wsg(WSGraph vp)

グラフィックデータの x軸を反転させる．
 
@param  vp  操作対象となるグラフィックデータ構造体．
@return 反転したグラフィックデータ．
*/
WSGraph  x_reverse_wsg(WSGraph vp)
{
    int  i, j, cy;
    WSGraph  wp;

    if (vp.gp==NULL) {
        memset(&wp, 0, sizeof(WSGraph));
        wp.state = JBXL_GRAPH_NODATA_ERROR;
        return wp;
    }
    wp = make_WSGraph(vp.xs, vp.ys, 1);
    if (wp.gp==NULL) {
        memset(&wp, 0, sizeof(WSGraph));
        wp.state = JBXL_GRAPH_MEMORY_ERROR;
        return wp;
    }

    for (j=0; j<vp.ys; j++) {
        cy = j*vp.xs;
        for (i=0; i<vp.xs; i++) {
            wp.gp[cy +i] = vp.gp[cy + vp.xs - 1 - i];
        }
    }
    return wp;
}


/**
void  topola(vector nv, double* cst, double* snt, double* csf, double* snf)

ベクトル nvの単位ベクトルを極座標 (1,θ,φ) へ変換する．
ただし，θφは sin, cosの値として返される．

@param         nv   方向ベクトル．
@param[out]    cst  指定しない．cosθの値が入る．
@param[out]    snt  指定しない．sinθの値が入る．
@param[in,out] csf  通常は cosφの値が入る．
                    sinθが0に近い場合は計算しないので，連続計算の場合は予め直前の cosφの値を入れて置く． 
@param[in,out] snf  通常は sinφの値が入る．
                    sinθが0に近い場合は計算しないので，連続計算の場合は予め直前の sinφの値を入れて置く．
*/
void  topola(vector nv, double* cst, double* snt, double* csf, double* snf)
{
    if (nv.n>EPS && nv.n!=1.0) {
        nv.x = nv.x/nv.n;
        nv.y = nv.y/nv.n;
        nv.z = nv.z/nv.n;
    }

    if (nv.z<-1.0) nv.z = -1.0;
    if (nv.z> 1.0) nv.z =  1.0;
    *cst = nv.z;
    *snt = sqrt(1.0-nv.z*nv.z);

    if (*snt<EPS) {
        *cst = Sign(*cst);
        *snt = 0.0;
        //*csf = 0.0;
        //*snf = 1.0;
    }
    else {
        *csf = nv.x / *snt;
        *snf = nv.y / *snt;
    }
    return;
}


/**
WSGraph  cut_object(WSGraph vp, int cc, IRBound* rb, int blank)

グラフィックデータから cc以上の輝度値を持つ部分を抜き出す．
 
@param      vp     操作対象となるグラフィックデータ構造体．
@param      cc     抜き出す画像の輝度値．これ以上御輝度値部分を抜き出す．
@param[out] rb     指定しない．抜き出された画像の境界情報が入る．NULL なら返さない．
@param      blank  余白．余白を付けた範囲は元の画像の範囲内に制限される．
 
@return 抜き出されたグラフィックデータ．
@retval JBXL_GRAPH_NODATA_ERROR @b stateメンバ: vp.gpが NULL，または cc以上の部分が無い．
*/
WSGraph  cut_object(WSGraph vp, int cc, IRBound* rb, int blank)
{
    int  i, j, k, cx, ax;
    WSGraph xp;
    IRBound dummy;

    memset(&xp, 0, sizeof(WSGraph));
    if (rb==NULL) rb = &dummy;
    init_IRBound(rb);
    if (vp.gp==NULL || vp.xs<=0 || vp.ys<=0) {
        xp.state = JBXL_GRAPH_NODATA_ERROR;
        return xp;
    }
    if (vp.zs<=0) vp.zs = 1;

    for (k=0; k<vp.zs; k++) 
    for (j=0; j<vp.ys; j++)
    for (i=0; i<vp.xs; i++) {
        cx = vp.xs*vp.ys*k + vp.xs*j + i;
        if (vp.gp[cx]>=cc) {
            rb->xmax = Max(rb->xmax, i);
            rb->ymax = Max(rb->ymax, j);
            rb->zmax = Max(rb->zmax, k);
            rb->xmin = Min(rb->xmin, i);
            rb->ymin = Min(rb->ymin, j);
            rb->zmin = Min(rb->zmin, k);
        }
    }
    if (rb->xmin>rb->xmax) {        // 対象が無い
        xp.state = JBXL_GRAPH_NODATA_ERROR;
        return xp;
    }

    if (blank!=0) {
        rb->xmax = Min((long)rb->xmax + blank, vp.xs-1);
        rb->ymax = Min((long)rb->ymax + blank, vp.ys-1);
        rb->zmax = Min((long)rb->zmax + blank, vp.zs-1);
        rb->xmin = Max((long)rb->xmin - blank, 0);
        rb->ymin = Max((long)rb->ymin - blank, 0);
        rb->zmin = Max((long)rb->zmin - blank, 0);
        if (rb->xmin>rb->xmax || rb->ymin>rb->ymax || rb->zmin>rb->zmax) {
            xp.state = JBXL_GRAPH_NODATA_ERROR;
            return xp;
        }
    }

    xp = make_WSGraph(rb->xmax - rb->xmin + 1, rb->ymax - rb->ymin + 1, rb->zmax - rb->zmin + 1);
    if (xp.gp==NULL) return xp;

    for (k=0; k<xp.zs; k++) {
        for (j=0; j<xp.ys; j++) {
            for (i=0; i<xp.xs; i++) {
                cx = xp.xs*xp.ys*k + xp.xs*j + i;
                ax = vp.xs*vp.ys*(k+rb->zmin) + vp.xs*(j+rb->ymin) + (i+rb->xmin);
                if (vp.gp[ax]>=cc) xp.gp[cx] = vp.gp[ax];
            }
        }
    }
    return xp;
}


/**
void  set_around(WSGraph vp, int cc)

2Dグラフィックデータの縁の部分の輝度値を ccにする．
         
@param  vp  操作対象となるグラフィックデータ構造体．
@param  cc  データの縁に設定する輝度値．
*/
void  set_around(WSGraph vp, int cc)
{
    int  i, px1, px2;

    if (vp.gp==NULL || vp.xs<=0 || vp.ys<=0) return;

    for (i=0; i<vp.xs; i++){
        px1 = i;
        px2 = (vp.ys-1)*vp.xs + i;
        vp.gp[px1] = cc;
        vp.gp[px2] = cc;
    }
    for (i=1; i<vp.ys-1; i++){
        px1 = vp.xs*i;
        px2 = vp.xs*(i+1) - 1;
        vp.gp[px1] = cc;
        vp.gp[px2] = cc;
    }
}


/**
WSGraph  zoom_WSGraph(WSGraph vp, int zm, int mode)

グラフィックデータ拡大する．

@param  vp    変換する Word型単純グラフィックデータ．2Dのみ (先頭のスライス)．
@param  zm    倍率 (1以上)．
@param  mode  モード．@b 1: 線形補間拡大，@b その他: 単純拡大

@return 拡大したグラフィックデータ．
@retval JBXL_GRAPH_NODATA_ERROR @b stateメンバ: vp.gpが NULL
@retval JBXL_GRAPH_IVDARG_ERROR @b stateメンバ: 倍率または拡大後のサイズが不正
*/
WSGraph  zoom_WSGraph(WSGraph vp, int zm, int mode)
{
    WSGraph  vx;
    int  i, j, k, l, m, n;
    sWord ws, wt;

    memset(&vx, 0, sizeof(WSGraph));
    if (vp.gp==NULL) {
        vx.state = JBXL_GRAPH_NODATA_ERROR;
        return vx;
    }
    if (zm<1 || vp.xs<=0 || vp.ys<=0 || vp.xs>INT_MAX/zm || vp.ys>INT_MAX/zm) {
        vx.state = JBXL_GRAPH_IVDARG_ERROR;
        return vx;
    }

    vx = make_WSGraph(vp.xs*zm, vp.ys*zm, 1);
    if (vx.gp==NULL) return vx;

    if (mode==1){
        for(j=0; j<vp.ys; j++) {
            for(i=0; i<vp.xs; i++) {
                m = i + j*vp.xs;
                n = (i + j*vx.xs)*zm;
                if(i==vp.xs-1) wt = 0;
                else           wt = (vp.gp[m+1] - vp.gp[m])/zm;
                if(j==vp.ys-1) ws = 0;
                else           ws = (vp.gp[m+vp.xs] - vp.gp[m])/zm;

                for(k=0; k<zm; k++) {
                    for(l=0; l<zm; l++) {
                        vx.gp[n+l+k*vx.xs] = ws*k + wt*l + vp.gp[m];
                    }
                }
            }
        }
    }
    else {
        for(j=0; j<vp.ys; j++) {
            for(i=0; i<vp.xs; i++) {
                m = i + j*vp.xs;
                n = (i + j*vx.xs)*zm;
                for(k=0; k<zm; k++) {
                    for(l=0; l<zm; l++) {
                        vx.gp[n+l+k*vx.xs] = vp.gp[m];
                    }
                }
            }
        }
    }
    return vx;
}


/**
WSGraph  grab_WSGraph(WSGraph vp, int x1, int y1, int x2, int y2)

WSGraph型データの (x1,y1)-(x2,y2)の矩形部分だけを取り出す．

(x1,y1)-(x2,y2)が元のデータのサイズを越える場合は,元のデータに合わせられる（負の座標も含む）．

@param  vp               操作対象グラフィックデータ (先頭のスライスを対象とする)
@param  (x1,y1),(x2,y2)  矩形の対角の座標．

@return 取り出したグラフィックデータ．
@retval JBXL_GRAPH_NODATA_ERROR @b stateメンバ: vp.gpが NULL
@retval JBXL_GRAPH_IVDARG_ERROR @b stateメンバ: 矩形が元のデータと重ならない
*/
WSGraph  grab_WSGraph(WSGraph vp, int x1, int y1, int x2, int y2)
{
    int  i, j, xs, xe, ys, ye, xsize, ysize;
    WSGraph xp;

    memset(&xp, 0, sizeof(WSGraph));
    if (vp.gp==NULL) {
        xp.state = JBXL_GRAPH_NODATA_ERROR;
        return xp;
    }

    xs = Max(Min(x1, x2), 0);
    xe = Min(Max(x1, x2), vp.xs-1);
    ys = Max(Min(y1, y2), 0);
    ye = Min(Max(y1, y2), vp.ys-1);
    if (xs>xe || ys>ye) {
        xp.state = JBXL_GRAPH_IVDARG_ERROR;
        return xp;
    }

    xsize = xe - xs + 1;
    ysize = ye - ys + 1;

    xp = make_WSGraph(xsize, ysize, 1);
    if (xp.gp==NULL) return xp;

    for (j=0; j<ysize; j++) {
        for (i=0; i<xsize; i++) {
            Px(xp, i, j) = Px(vp, i+xs, j+ys);
        }
    }
    return xp;
}


/**
void  copy_WSGraph(WSGraph src, WSGraph dst)

WSGraph型データのバッファ部をコピーする．とにかくコピーする．できるだけコピーする．

バッファ部の先頭から，小さい方の要素数だけコピーし，コピー先の残りは 0 にする．
コピー元とコピー先の画像サイズ (xs, ys) が異なる場合，画像としての位置関係は保たれない．
どちらかの gpが NULL，またはサイズが不正な場合は何もしない．

@param  src  コピー元グラフィックデータ
@param  dst  コピー先グラフィックデータ
*/
void  copy_WSGraph(WSGraph src, WSGraph dst)
{
    int  i, ssz, dsz, sz;

    if (src.gp==NULL || dst.gp==NULL) return;
    if (src.zs<=0) src.zs = 1;
    if (dst.zs<=0) dst.zs = 1;
    if (src.xs<=0 || src.ys<=0 || src.xs>INT_MAX/src.ys || src.xs*src.ys>INT_MAX/src.zs) return;
    if (dst.xs<=0 || dst.ys<=0 || dst.xs>INT_MAX/dst.ys || dst.xs*dst.ys>INT_MAX/dst.zs) return;

    ssz = src.xs*src.ys*src.zs;
    dsz = dst.xs*dst.ys*dst.zs;
    sz  = Min(ssz, dsz);

    for (i=0;  i<sz;  i++) dst.gp[i] = src.gp[i];
    for (i=sz; i<dsz; i++) dst.gp[i] = 0;
    return;
}


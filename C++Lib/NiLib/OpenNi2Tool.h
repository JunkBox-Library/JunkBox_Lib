#ifndef  __JBXL_OPENNI2_TOOL_H_
#define  __JBXL_OPENNI2_TOOL_H_

/**
@brief    OpenNI2/NiTE2 用の，ユーザの追跡とジョイントのデータの取得を行うクラス COpenNiTool の宣言
@file     OpenNi2Tool.h
@author   Fumi.Iseki (C)

OpenNiTool.h の OpenNI 1 用のクラスと同じ名前で，使用する SDK によって切り替わる．
*/

//
#ifdef ENABLE_OPENNI2
#ifdef ENABLE_OPENNI
#undef ENABLE_OPENNI
#endif
#endif


#ifdef ENABLE_OPENNI2


///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// OpenNI2
//

#include  "OpenNi2Device.h"
#include  "NiDevice.h"


namespace jbxl {


////////////////////////////////////////////////////////
// compatible for OpenNI ver 1.x

typedef struct XnVector3D
{
    double X;
    double Y;
    double Z;
} XnVector3D;


//
typedef struct XnMatrix3X3
{
    double elements[9];
} XnMatrix3X3;


typedef XnVector3D XnPoint3D;


#define XN_SKEL_PROFILE_ALL     2
#define XN_SKEL_PROFILE_UPPER   3


///////////////////////////////////////////////////////////
//

/// OpenNI2 と NiTE で骨格の検出を行う上位のクラス．OpenNI 1 用の同名のクラス（OpenNiTool.h）と同じ使い方ができる．
class  COpenNiTool
{
public:
    COpenNiTool(void);
    virtual ~COpenNiTool(void) { free();}


private:
    COpenNi2Device* device;
    COpenNi2Device* dev_backup;

public:
    Buffer          m_err_mesg;   ///< エラーの理由

    unsigned int    tracking_user;
    unsigned int    tracking_deny;

public:
    BOOL        init(BOOL use_camera);
    void        free(void);   ///< デバイスと，退避したデバイスを解放する
    void        delete_Device(void);   ///< 現在のデバイスを解放する
    
    void        clear_JointsData(void);   ///< ジョイントの位置と回転のデータを全て 0 にする
    void        clear_JointsPosData(void);   ///< ジョイントの位置のデータを全て 0 にする
    void        clear_JointsRotData(void);   ///< ジョイントの回転のデータを全て 0 にする

    nite::UserData* get_Avatar(unsigned int id);

public:
    // Joints
    void        get_JointsPositionData(unsigned int nId);
    void        get_JointsRotationData(unsigned int nId);   ///< OpenNI2 では未対応．回転のデータを全て 0 にするだけ

    XnVector3D  joint_PositionData(int joint);
    XnMatrix3X3 joint_RotationData(int joint);   ///< ジョイントの回転を返す．OpenNI2 では未対応なので全て 0
    double      joint_PositionConfidence(int joint);
    double      joint_RotationConfidence(int joint);   ///< ジョイントの回転の信頼度を返す．OpenNI2 では未対応なので 0

public:
    // Detection
    BOOL         start_Detection(int profile, double smooth);   ///< 骨格の検出を始める．引数は COpenNi2Device::setup_Tracking() を参照．既に検出中の場合と失敗した場合は FALSE
    BOOL         stop_Detection(void);

    unsigned int get_TrackingUser(void);   ///< 追跡するユーザを探して，その ID を返す．新しいユーザの場合は骨格の追跡を始める．いない場合は 0
    void         set_DenyTrackingSearch(unsigned int user);

    // Device
    BOOL        backupDevice(void);
    BOOL        restoreDevice(void);

protected:
// Data
    XnVector3D  jointPosData[OPENNI_JOINT_NUM];         // no data at [0]
    XnMatrix3X3 jointRotData[OPENNI_JOINT_NUM];         // no data at [0]
    double      jointPosConfidence[OPENNI_JOINT_NUM];
    double      jointRotConfidence[OPENNI_JOINT_NUM];

// device Interface
public:
    ONI_EnuDev getEnuDevice(void) { if (device!=NULL) return device->m_enu_dev; else return EnuDev_Unknown;} 

    BOOL    initDevice(BOOL image) { if (device!=NULL) return device->init(image); else return FALSE;}
    BOOL    initDevice(char* fname, BOOL image) { if (device!=NULL) return device->init(fname, image); else return FALSE;}

    BOOL    resetDevice(BOOL image) { deleteDepth(); deleteImage(); return initDevice(image);}
    BOOL    resetDevice(char* fname, BOOL image) { deleteDepth(); deleteImage(); return initDevice(fname, image);}

    BOOL    hasBackupDev(void)     { if (dev_backup!=NULL) return TRUE; else return FALSE;}   ///< backupDevice() で退避したデバイスがあるか
    void    deleteBackupDev(void)  { if (dev_backup!=NULL) { delete(dev_backup); dev_backup=NULL;}}   ///< 退避したデバイスを解放する

    int     getDevState(void)      { if (device!=NULL) return device->m_state; else return NI_STATE_UNKNOWN;}
    void    setDevState(int state) { if (device!=NULL) device->m_state = state;}

    BOOL    hasContext(void)   { if (device!=NULL && device->context!=NULL) return TRUE; else return FALSE;}
    BOOL    hasImageGen(void)  { if (device!=NULL && device->image!=NULL)   return TRUE; else return FALSE;}
    BOOL    hasDepthGen(void)  { if (device!=NULL && device->depth!=NULL)   return TRUE; else return FALSE;}

    BOOL    createContext(void){ if (device!=NULL) return device->create_Context(); else return FALSE;}
    BOOL    createImage(void)  { if (device!=NULL) return device->create_Image();   else return FALSE;}
    BOOL    createDepth(void)  { if (device!=NULL) return device->create_Depth();   else return FALSE;}

    void    deleteContext(void){ if (device!=NULL) device->delete_Context();}
    void    deleteImage(void)  { if (device!=NULL) device->delete_Image();}
    void    deleteDepth(void)  { if (device!=NULL) device->delete_Depth();}

    //
    BOOL    waitStreamData(void) { if (device!=NULL) return device->wait_StreamData(); else return FALSE;}   ///< COpenNi2Device::wait_StreamData() を呼ぶ．デバイスが無い場合は FALSE

    BOOL    setImageData(void) { if (device!=NULL) return device->set_ImageData(); else return FALSE;}
    BOOL    setDepthData(void) { if (device!=NULL) return device->set_DepthData(); else return FALSE;}
    BOOL    setSceneData(void) { if (device!=NULL) return device->set_SceneData(); else return FALSE;}
    //
    uByte*  getImageData(void) { if (device!=NULL) return device->get_ImageData(); else return NULL; }
    uByte*  getDepthData(void) { if (device!=NULL) return device->get_DepthData(); else return NULL; }
    uByte*  getSceneData(void) { if (device!=NULL) return device->get_SceneData(); else return NULL; } 

    //
    /// ユーザ user が検出されているか
    BOOL    isTracking(unsigned int user)
    {
        nite::UserData* avatar = get_Avatar(user);
        if (avatar==NULL || avatar->isLost()) return FALSE;
        return TRUE;
    }

    //
    /// ユーザ user の骨格の追跡を止める
    void    stopTracking(unsigned int user)
    { 
        if (device!=NULL && device->user!=NULL) {
            device->user->stopSkeletonTracking((nite::UserId)user);
        }
    }
    
    //
    /// カラー画像と深度を左右反転するかを設定する
    void    setGlobalMirror(BOOL mirror)
    {
        if (device!=NULL) {
            bool mirr = false;
            if (mirror) mirr = true;
            if (device->image!=NULL) device->image->setMirroringEnabled(mirr);
            if (device->depth!=NULL) device->depth->setMirroringEnabled(mirr);
        }
    }

    //
    int     getXSize(void)  { if (device!=NULL) return device->m_xsize; else return 0;}
    int     getYSize(void)  { if (device!=NULL) return device->m_ysize; else return 0;}
    int     getFPS(void)    { if (device!=NULL) return device->m_nfps;  else return 0;}
    
    //
    void    setViewPoint(void) {}   ///< OpenNI2 では未対応．何もしない

    //
    /// 深度の座標 (dx, dy) と深度 dz を，カラー画像の座標 (*ix, *iy) に変換する．ストリームが無い場合は何もしない
    void    convertDepth2Image(int dx, int dy, unsigned short dz, int* ix, int* iy)
    {
        if (device!=NULL && device->image!=NULL && device->depth!=NULL) {
            openni::CoordinateConverter::convertDepthToColor(*(device->depth), *(device->image), dx, dy, (openni::DepthPixel)dz, ix, iy);
        }
    }

    //
    /// c 個の実空間の座標 a を，深度画像の座標 b に変換する．Z は設定しない．検出中でない場合は b を全て 0 にする
    void    convert2Projective(unsigned int c, XnPoint3D* a, XnPoint3D* b)
    {
        if (device==NULL || device->user==NULL) {      // 以前は device==NULL のときに device->user を読んでいた
            memset(b, 0, c*sizeof(XnPoint3D));
            return;
        }
        //
        for (unsigned int i=0; i<c; i++) {
            float bx = 0.0f, by = 0.0f;             // NiTE の出力は float (XnVector3D は double)
            device->user->convertJointCoordinatesToDepth((float)a->X, (float)a->Y, (float)a->Z, &bx, &by);
            b->X = bx;
            b->Y = by;
            a++;
            b++;
        }
        //
        // 本当はさらに Image座標系に変換しないといけない．
    }

    //
    BOOL    startRecorde(char* file_name, BOOL use_image) { 
        if (device!=NULL) return device->start_Recorde(file_name, use_image); 
        else return FALSE;
    }
    //
    void    stopRecorde(void) { if (device!=NULL) device->stop_Recorde();}
    
    //
    void    playerSetRepeat(BOOL rep) {}   ///< OpenNI2 では未対応．何もしない
    void    playerSetSeek(int tm) {}   ///< OpenNI2 では未対応．何もしない

    // USB
    BOOL    open_USBDevice(void)   { if (device!=NULL) return device->open_USB_Device(); else return FALSE;}
    void    close_USBDevice(void)  { if (device!=NULL) device->close_USB_Device();}
    void    set_LEDColor(int col)  { if (device!=NULL) device->set_LED_Color(col);}
    void    set_TiltMotor(int ang) { if (device!=NULL) device->set_Tilt_Motor(ang);}
};


}       // namespace


#endif

#endif  // __JBXL_OPENNI2_TOOL_H_



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Information

/*
XnTypes.h

typedef enum XnSkeletonJoint
{
    XN_SKEL_HEAD            = 1,
    XN_SKEL_NECK            = 2,
    XN_SKEL_TORSO           = 3,
    XN_SKEL_WAIST           = 4,

    XN_SKEL_LEFT_COLLAR     = 5,
    XN_SKEL_LEFT_SHOULDER   = 6,
    XN_SKEL_LEFT_ELBOW      = 7,
    XN_SKEL_LEFT_WRIST      = 8,
    XN_SKEL_LEFT_HAND       = 9,
    XN_SKEL_LEFT_FINGERTIP  =10,

    XN_SKEL_RIGHT_COLLAR    =11,
    XN_SKEL_RIGHT_SHOULDER  =12,
    XN_SKEL_RIGHT_ELBOW     =13,
    XN_SKEL_RIGHT_WRIST     =14,
    XN_SKEL_RIGHT_HAND      =15,
    XN_SKEL_RIGHT_FINGERTIP =16,

    XN_SKEL_LEFT_HIP        =17,
    XN_SKEL_LEFT_KNEE       =18,
    XN_SKEL_LEFT_ANKLE      =19,
    XN_SKEL_LEFT_FOOT       =20,

    XN_SKEL_RIGHT_HIP       =21,
    XN_SKEL_RIGHT_KNEE      =22,
    XN_SKEL_RIGHT_ANKLE     =23,
    XN_SKEL_RIGHT_FOOT      =24 
} XnSkeletonJoint;
*/


/*
NiteCEnums.h

typedef enum
{
    NITE_JOINT_HEAD,
    NITE_JOINT_NECK,

    NITE_JOINT_LEFT_SHOULDER,
    NITE_JOINT_RIGHT_SHOULDER,
    NITE_JOINT_LEFT_ELBOW,
    NITE_JOINT_RIGHT_ELBOW,
    NITE_JOINT_LEFT_HAND,
    NITE_JOINT_RIGHT_HAND,

    NITE_JOINT_TORSO,

    NITE_JOINT_LEFT_HIP,
    NITE_JOINT_RIGHT_HIP,
    NITE_JOINT_LEFT_KNEE,
    NITE_JOINT_RIGHT_KNEE,
    NITE_JOINT_LEFT_FOOT,
    NITE_JOINT_RIGHT_FOOT,
} NiteJointType;
*/


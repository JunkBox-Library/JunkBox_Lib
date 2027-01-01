#ifndef  __JBXL_OPENNI2_DEV_H_
#define  __JBXL_OPENNI2_DEV_H_

/**
@brief    OpenNI2/NiTE2 のデバイスを扱うクラス COpenNi2Device の宣言と，ライブラリの初期化・終了の関数
@file     OpenNi2Device.h
*/

#ifdef  ENABLE_OPENNI2

#ifdef WIN32
//#pragma warning(disable:4996)
#pragma warning(disable:4005)       // INT8_MIN etc マクロの再定義
#endif

#include  <OpenNI.h>
#include  <NiTE.h>

#include  "NiDevice.h"
#include  "common++.h"
#include  "tools++.h"
#include  "buffer.h"

//
namespace jbxl {


#define   OPENNI2_DEVICE_PS1080     "PS1080"
#define   OPENNI2_DEVICE_KINECT     "Kinect"
#define   OPENNI2_DEVICE_ONIFILE    "oni File"

//
#define   OPENNI2_STREAM_DATA_NUM   3

#define   OPENNI2_DEPTH_FLAG        0x01
#define   OPENNI2_IMAGE_FLAG        0x02
//#define   OPENNI2_AUDIO_FLAG      0x04

#define   OPENNI2_DEPTH_INDEX       0
#define   OPENNI2_IMAGE_INDEX       1
//#define   OPENNI2_AUDIO_INDEX     2


/// OpenNI2 と NiTE のデバイス．深度，カラー画像，ユーザの検出を扱う．通常は COpenNiTool から使用する．
class  COpenNi2Device
{
public:
    COpenNi2Device(void);
    virtual ~COpenNi2Device(void) { free();}

    ONI_EnuDev  m_enu_dev;   ///< 開いているデバイスの種類

    int      m_state;   ///< 状態 (NI_STATE_...)
    BOOL     m_has_camera;   ///< カラー画像を使用するか．FALSE の場合，create_Image() は失敗する
    Buffer   m_err_mesg;   ///< エラーの理由
    Buffer   m_dev_name;

    int      m_xsize;
    int      m_ysize;
    int      m_nfps;

public:
    BOOL    init(BOOL use_image);
    BOOL    init(char* fname, BOOL use_image);   ///< ONI ファイル fname を開いて再生する．失敗した場合は FALSE で，理由は m_err_mesg に入る
    void    free(void);   ///< 録画，検出，ストリーム，デバイスを全て解放する

    // Generators
    BOOL    create_Context(char* fname=NULL);
    BOOL    create_Recorder(char* fname, BOOL use_image);

    BOOL    create_Image(void);   ///< カラー画像のストリームを作って開始する．既にあるストリームは作り直す．失敗した場合は FALSE
    BOOL    create_Depth(void);   ///< 深度のストリームを作って開始する．既にあるストリームは作り直す．失敗した場合は FALSE
    BOOL    create_User(void);   ///< ユーザの検出（NiTE の UserTracker）を作る．失敗した場合は FALSE

    void    delete_Context(void);   ///< デバイスを閉じて解放する
    void    delete_Recorder(void);   ///< 録画を止めて解放する

    void    delete_Image(void);   ///< カラー画像のストリームを止めて解放する
    void    delete_Depth(void);   ///< 深度のストリームを止めて解放する
    void    delete_User(void);   ///< ユーザの検出を解放する

public:
    BOOL    wait_StreamData(void);      // 全てのストリームのフレームが揃ったら TRUE．期限 (NI_STREAM_WAIT_TIME) 切れ・エラーは FALSE

    BOOL    set_ImageData(void);   ///< wait_StreamData() で読んだカラー画像が有効なら TRUE
    BOOL    set_DepthData(void);   ///< wait_StreamData() で読んだ深度が有効なら TRUE
    BOOL    set_SceneData(void);

    uByte*  get_ImageData(void) { if (imageFrame.isValid()) return (uByte*)imageFrame.getData(); else return NULL;}   ///< カラー画像（RGB 各 8bit）へのポインタ．解放しない．無い場合は NULL
    uByte*  get_DepthData(void) { if (depthFrame.isValid()) return (uByte*)depthFrame.getData(); else return NULL;}   ///< 深度（16bit，mm）へのポインタ．解放しない．無い場合は NULL
    uByte*  get_SceneData(void) { if (userFrame.isValid())  return (uByte*)userFrame.getUserMap().getPixels(); else return NULL;}   ///< 画素毎のユーザの番号の配列へのポインタ．解放しない．無い場合は NULL

public:
    openni::Device*         context;

    openni::VideoStream*    image;
    openni::VideoStream*    depth;
//  openni::VideoStream*    audio;

    openni::VideoFrameRef   imageFrame;
    openni::VideoFrameRef   depthFrame;
//  openni::VideoFrameRef   audioFrame;

    openni::VideoMode       imageMode;
    openni::VideoMode       depthMode;

    openni::Recorder*       recorder;

    // NiTE
    nite::UserTracker*      user;
    nite::UserTrackerFrameRef userFrame;

private:
    unsigned char   m_stream_flg;
    int             m_stream_num;
    BOOL            m_has_image_data;
    BOOL            m_has_depth_data;
//  BOOL            m_has_audio_data;

    openni::VideoStream*    m_streams[OPENNI2_STREAM_DATA_NUM];     // 存在するストリームを前から詰めて並べる

    void    update_Streams(void);

public:
    //
    BOOL     setup_Tracking(int profile, double smooth);   ///< 骨格の平滑化の強さ smooth を設定する．profile は使用しない．失敗した場合は FALSE

    // File
    BOOL     start_Recorde(char* file_name, BOOL use_image);   ///< ONI ファイル file_name に録画を始める．同じ名前のファイルは削除する．失敗した場合は FALSE
    void     stop_Recorde(void);   ///< 録画を止める

public:
    // USB
    BOOL    open_USB_Device (void)  { return FALSE;}   ///< OpenNI2 では未対応．常に FALSE
    void    close_USB_Device(void)  {}   ///< OpenNI2 では未対応．何もしない
    void    set_LED_Color (int col) {}   ///< OpenNI2 では未対応．何もしない
    void    set_Tilt_Motor(int ang) {}   ///< OpenNI2 では未対応．何もしない
};



////////////////////////////////////////////////////////////////////////////////////
//

Buffer  initialize_OpenNI2(void);   ///< OpenNI2 を初期化する．成功した場合は buf が NULL，失敗した場合はエラーの文字列（要 free_Buffer()）
void    shutdown_OpenNI2(void);   ///< OpenNI2 を終了する

Buffer  initialize_NiTE2(void);   ///< NiTE2 を初期化する．成功した場合は buf が NULL，失敗した場合はエラーの文字列（要 free_Buffer()）
void    shutdown_NiTE2(void);   ///< NiTE2 を終了する


}       // namespace


#endif  // ENABLE_OPENNI2

#endif

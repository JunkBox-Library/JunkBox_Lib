/**
@brief    OpenNI2/NiTE2 によるデバイスの接続，カラー画像・深度・ユーザ情報の取得，録画を行うクラス COpenNi2Device の実装
@file     OpenNi2Device.cpp

ENABLE_OPENNI2 が定義されている場合だけ有効になる．
*/

#include  "OpenNi2Device.h"
#include  <chrono>

#ifdef  ENABLE_OPENNI2


using namespace jbxl;


COpenNi2Device::COpenNi2Device(void)
{
    context      = NULL;
    recorder     = NULL;

    image        = NULL;
    depth        = NULL;
//  audio        = NULL;
    user         = NULL;

    m_enu_dev    = EnuDev_Unknown;
    m_has_camera = TRUE;
    m_err_mesg   = make_Buffer(LMESG);

    m_state      = NI_STATE_DETECT_STOPPED;
    m_xsize      = OPENNI_DEPTH_XSIZE;
    m_ysize      = OPENNI_DEPTH_YSIZE;
    m_nfps       = OPENNI_DEPTH_FPS;

    //
    m_has_image_data = TRUE;
    m_has_depth_data = TRUE;
//  m_has_audio_data = TRUE;

    m_stream_flg = 0x00;
    m_stream_num = 0;
    for (int s=0; s<OPENNI2_STREAM_DATA_NUM; s++) m_streams[s] = NULL;

    // Video Mode
    imageMode.setFps(m_nfps);
    imageMode.setResolution(m_xsize, m_ysize);
    imageMode.setPixelFormat(openni::PIXEL_FORMAT_RGB888);

    depthMode.setFps(m_nfps);
    depthMode.setResolution(m_xsize, m_ysize);
    depthMode.setPixelFormat(openni::PIXEL_FORMAT_DEPTH_1_MM);
}


/**
BOOL  COpenNi2Device::init(BOOL use_image)

デバイスを開き，Depth (と use_image なら Image) のストリームを開始する．@n
既にあるストリームは作り直す．失敗した場合は，ここで作ったストリームとデバイスを解放する (エラーは m_err_mesg)．
*/
BOOL  COpenNi2Device::init(BOOL use_image)
{
    delete_Image();
    delete_Depth();

    m_enu_dev = EnuDev_None;

    BOOL ret = create_Context();
    if (ret && use_image) ret = create_Image();
    if (ret) ret = create_Depth();
    if (ret) {
        const openni::DeviceInfo info = context->getDeviceInfo();
        DEBUG_INFO("INFO: COpenNi2Device::init(): Device Name = %s", info.getName());
        //
        if      (!strcasecmp(info.getName(), OPENNI2_DEVICE_PS1080))  m_enu_dev = EnuDev_PS1080;
        else if (!strcasecmp(info.getName(), OPENNI2_DEVICE_KINECT))  m_enu_dev = EnuDev_Kinect;
        else if (!strcasecmp(info.getName(), OPENNI2_DEVICE_ONIFILE)) m_enu_dev = EnuDev_OniFile;
    }
    else {
        delete_Image();
        delete_Depth();
        delete_Context();
    }
    return ret;
}


BOOL  COpenNi2Device::init(char* fname, BOOL use_image)
{
    m_enu_dev = EnuDev_None;

    if (fname==NULL) {
        copy_s2Buffer("ERROR: COpenNi2Device::init(): File name is NULL.", &m_err_mesg);
        return FALSE;
    }

    delete_Image();
    delete_Depth();

    BOOL ret = create_Context(fname);
    if (ret && use_image) ret = create_Image();
    if (ret) ret = create_Depth();
    if (ret) m_enu_dev = EnuDev_OniFile;
    else {
        delete_Image();
        delete_Depth();
        delete_Context();
    }
    return ret;
}


void  COpenNi2Device::free(void)
{
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleting Recorder ...");
    delete_Recorder();
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleting User Tracker ...");
    delete_User();          // デバイスより先に解放する
    //
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleting Image ...");
    delete_Image();
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleting Depth ...");
    delete_Depth();
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleting Context ...");
    delete_Context();
    DEBUG_MESG("LOG: COpenNi2Device::free(): deleted Generators.");
    //
    free_Buffer(&m_err_mesg);

    DEBUG_MESG("LOG: COpenNi2Device::free(): END");
}



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Create/Delete Generators

/// デバイスを開く．fname に ONI ファイルを指定すると録画を再生し，NULL なら最初に見つかったデバイスを使う．
BOOL  COpenNi2Device::create_Context(char* fname)
{
    if (context==NULL) {
        context = new openni::Device();
        if (context==NULL) {
            DEBUG_ERROR("ERROR: COpenNi2Device::create_Context(): context is NULL!!");
            return FALSE;
        }
    }
    else context->close();

    const char* uri = fname;
    if (uri==NULL) uri = openni::ANY_DEVICE;

    openni::Status ret = context->open(uri);
    if (ret!=openni::STATUS_OK) {
        DEBUG_ERROR("ERROR: COpenNi2Device::create_Context(): Device Open Error!! (%d)", ret);
        copy_s2Buffer("ERROR: COpenNi2Device::create_Context(): Device Open Error!! ", &m_err_mesg);
        cat_s2Buffer (openni::OpenNI::getExtendedError(), &m_err_mesg);
        deleteNull(context);
        return FALSE;
    }
    //
    //context->setDepthColorSyncEnabled(true);

    DEBUG_INFO("INFO: COpenNi2Device::create_Context(): created Context.");
    return TRUE;
}


/// 深度（と use_image が TRUE ならカラー画像）を，ONI ファイル fname に録画する準備をする．
BOOL  COpenNi2Device::create_Recorder(char* fname, BOOL use_image)
{
    if (fname==NULL) {
        copy_s2Buffer("ERROR: COpenNi2Device::create_Recorder(): File name is NULL.", &m_err_mesg);
        return FALSE;
    }
    if (depth==NULL || (use_image && image==NULL)) {
        copy_s2Buffer("ERROR: COpenNi2Device::create_Recorder(): Image or Depth Stream is NULL.", &m_err_mesg);
        return FALSE;
    }

    delete_Recorder();      // 既にある Recorder は止めて解放する
    recorder = new openni::Recorder();

    openni::Status ret = recorder->create(fname);
    if (ret!=openni::STATUS_OK) {
        deleteNull(recorder);
        DEBUG_ERROR("ERROR: COpenNi2Device::create_Recorder: File Open Error.");
        copy_s2Buffer("ERROR: COpenNi2Device::create_Recorder: File Open Error.", &m_err_mesg);
        return FALSE;
    }   
    
    ret = recorder->attach(*depth, true);
    if (ret==openni::STATUS_OK && use_image) ret = recorder->attach(*image, true);
    if (ret!=openni::STATUS_OK) {
        deleteNull(recorder);
        DEBUG_ERROR("ERROR: COpenNi2Device::create_Recorder: Stream Attach Error.");
        copy_s2Buffer("ERROR: COpenNi2Device::create_Recorder: Stream Attach Error.", &m_err_mesg);
        return FALSE;
    }

    DEBUG_INFO("INFO: COpenNi2Device::create_Recorder(): created Recorder.");
    return TRUE;
}


BOOL  COpenNi2Device::create_Image(void)
{
    if (!m_has_camera) return FALSE;

    if (context==NULL) {
        copy_s2Buffer("ERROR: COpenNi2Device::create_Image(): context is NULL.", &m_err_mesg);
        return FALSE;
    }

    delete_Image();         // 既にあるストリームは解放する
    image = new openni::VideoStream();

    openni::Status ret = image->create(*context, openni::SENSOR_COLOR);
    if (ret!=openni::STATUS_OK) {
        deleteNull(image);
        copy_s2Buffer("ERROR: COpenNi2Device::create_Image(): Craete Error.", &m_err_mesg);
        return FALSE;
    }

    ret = image->start();
    if (ret!=openni::STATUS_OK) {
        deleteNull(image);
        copy_s2Buffer("ERROR: COpenNi2Device::create_Image(): Start Error.", &m_err_mesg);
        return FALSE;
    }

    image->setVideoMode(imageMode);

    update_Streams();

    DEBUG_INFO("INFO: COpenNi2Device::create_Image(): created Image Stream.");
    return TRUE;
}


BOOL  COpenNi2Device::create_Depth(void)
{
    if (context==NULL) {
        copy_s2Buffer("ERROR: COpenNi2Device::create_Depth(): context is NULL.", &m_err_mesg);
        return FALSE;
    }

    delete_Depth();         // 既にあるストリームは解放する
    depth = new openni::VideoStream();

    openni::Status ret = depth->create(*context, openni::SENSOR_DEPTH);
    if (ret!=openni::STATUS_OK) {
        deleteNull(depth);
        copy_s2Buffer("ERROR: COpenNi2Device::create_Depth(): Craete Error.", &m_err_mesg);
        return FALSE;
    }

    ret = depth->start();
    if (ret!=openni::STATUS_OK) {
        deleteNull(depth);
        copy_s2Buffer("ERROR: COpenNi2Device::create_Depth(): Start Error.", &m_err_mesg);
        return FALSE;
    }

    depth->setVideoMode(depthMode);

    update_Streams();

    DEBUG_INFO("INFO: COpenNi2Device::create_Depth(): created Depth Stream.");
    return TRUE;
}


BOOL  COpenNi2Device::create_User(void)
{
    delete_User();          // 既にある User Tracker は解放する
    user = new nite::UserTracker();

    nite::Status ret = user->create(context);   // context==NULL is OK
    if (ret!=nite::STATUS_OK) {
        deleteNull(user);
        copy_s2Buffer("ERROR: COpenNi2Device::create_User(): Create Error", &m_err_mesg);
        return FALSE;
    }

    DEBUG_INFO("INFO: COpenNi2Device::create_User(): created User Tracker.");
    return TRUE;
}



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Delete Generators

// 無効になったデバイス (ケーブルが抜けた場合など) も解放する
void  COpenNi2Device::delete_Context(void)
{
    if (context==NULL) return;
    //
    if (context->isValid()) context->close();
    delete(context);
    context = NULL;

    return;
}


void    COpenNi2Device::delete_Recorder(void)
{
    if (recorder==NULL) return;
    //
    int prev_state = m_state;
    m_state = NI_STATE_SAVE_WORKING;
    {
        if (recorder->isValid()) recorder->stop();
        DEBUG_INFO("INFO: COpenNi2Device::delete_Recorder(): Recorder Stopped.");
        delete(recorder);
        recorder = NULL;
    }
    m_state = prev_state;

    return;
}


void  COpenNi2Device::delete_Image(void)
{
    if (imageFrame.isValid()) imageFrame.release();
    if (image!=NULL) {
        if (image->isValid()) image->stop();
        delete(image);              // デストラクタで destroy() される
        image = NULL;
    }
    update_Streams();
    return;
}


void  COpenNi2Device::delete_Depth(void)
{
    if (depthFrame.isValid()) depthFrame.release();
    if (depth!=NULL) {
        if (depth->isValid()) depth->stop();
        delete(depth);              // デストラクタで destroy() される
        depth = NULL;
    }
    update_Streams();
    return;
}


/**
void  COpenNi2Device::update_Streams(void)

image, depth から，待ち受けるストリームの一覧 (m_streams, m_stream_flg, m_stream_num) を作り直す．@n
m_streams は存在するストリームを前から詰めて並べる (waitForAnyStream() にそのまま渡せるように)．
*/
void  COpenNi2Device::update_Streams(void)
{
    m_stream_flg = 0x00;
    m_stream_num = 0;
    for (int s=0; s<OPENNI2_STREAM_DATA_NUM; s++) m_streams[s] = NULL;

    if (depth!=NULL) {
        m_streams[m_stream_num++] = depth;
        m_stream_flg |= OPENNI2_DEPTH_FLAG;
    }
    if (image!=NULL) {
        m_streams[m_stream_num++] = image;
        m_stream_flg |= OPENNI2_IMAGE_FLAG;
    }
    return;
}


void  COpenNi2Device::delete_User(void)
{
    if (userFrame.isValid()) userFrame.release();
    if (user!=NULL) {
        delete(user);               // デストラクタで destroy() される
        user = NULL;
    }
    return;
}



/////////////////////////////////////////////////////////////////////////////////////////////////////
// File

BOOL  COpenNi2Device::start_Recorde(char* file_name, BOOL use_image)
{
    DEBUG_INFO("INFO: COpenNi2Device::start_Recorde(): Recorder Starting ...");
    if (file_name==NULL) {
        copy_s2Buffer("ERROR: COpenNi2Device::start_Recorde: File name is NULL.", &m_err_mesg);
        return FALSE;
    }

    BOOL ret = FALSE;
    unlink(file_name);
    
    int prev_state = m_state;
    m_state = NI_STATE_SAVE_WORKING;
    {
        Sleep(NI_WORKING_WAIT_TIME);
        ret = create_Recorder(file_name, use_image);
        if (ret) {
            openni::Status nc = recorder->start();
            if (nc!=openni::STATUS_OK) {
                copy_s2Buffer("ERROR: COpenNi2Device::start_Recorde: Start Error.", &m_err_mesg);
                ret = FALSE;
            }
        }
    }
    m_state = prev_state;

    if (ret) {
        DEBUG_INFO("INFO: COpenNi2Device::start_Recorde(): Recorder Started.");
    }
    else {
        delete_Recorder();
        unlink(file_name);
        DEBUG_INFO("INFO: COpenNi2Device::start_Recorde(): Recorder can not Start.");
    }
    
    return ret;
}


void  COpenNi2Device::stop_Recorde(void)
{
    DEBUG_INFO("INFO: COpenNi2Device::stop_Recorde(): Recorder Stopping ...");
    delete_Recorder();
}



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//

BOOL  COpenNi2Device::setup_Tracking(int profile, double smooth)
{
    if (user!=NULL) {
        nite::Status nc = user->setSkeletonSmoothingFactor(smooth);
        if (nc==nite::STATUS_OK) return TRUE;
    }

    return FALSE;
}



////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Set Data

/**
BOOL  COpenNi2Device::wait_StreamData(void)

全てのストリーム (depth と，あれば image) のフレームが揃うまで待つ．@n
待機全体の期限は NI_STREAM_WAIT_TIME ms．期限内に揃わない場合は FALSE を返す．
期限は通知の有無に関係なく数えるので，一方のストリームだけが届き続ける場合や，readFrame() が失敗し続ける場合も抜ける．
1回の待ちは NI_WORKING_WAIT_TIME ms (期限までの残りの方が短ければ残り)．OpenNI がエラーを返した場合もやめる．

@retval TRUE  全てのストリームのフレームを読んだ．
@retval FALSE ストリームが無い，期限切れ，またはエラー．m_has_image_data, m_has_depth_data で読めたものを確認できる．
*/
BOOL  COpenNi2Device::wait_StreamData(void)
{
    unsigned char flag = 0x00;
    int stream_idx = -1;

    m_has_image_data = FALSE;
    m_has_depth_data = FALSE;
//  m_has_audio_data = FALSE;

    if (m_stream_num<=0) return FALSE;      // 以前はストリームが無いと無限ループになっていた

    const std::chrono::steady_clock::time_point deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(NI_STREAM_WAIT_TIME);

    while ((flag & m_stream_flg)!=m_stream_flg) {
        long long remain = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
                                deadline - std::chrono::steady_clock::now()).count();
        if (remain<=0) {
            DEBUG_WARN("WARNING: COpenNi2Device::wait_StreamData(): Timeout.");
            return FALSE;
        }
        int timeout = (int)Min(remain, (long long)NI_WORKING_WAIT_TIME);

        openni::Status rc = openni::OpenNI::waitForAnyStream(m_streams, m_stream_num, &stream_idx, timeout);
        if (rc==openni::STATUS_TIMEOUT) continue;
        if (rc!=openni::STATUS_OK || stream_idx<0 || stream_idx>=m_stream_num) {
            DEBUG_ERROR("ERROR: COpenNi2Device::wait_StreamData(): Wait Error!! (%d)", rc);
            return FALSE;
        }

        // m_streams は詰めて並べているので，ポインタでどのストリームかを判定する
        openni::VideoStream* stream = m_streams[stream_idx];
        if (stream!=NULL && stream==image) {
            if (image->readFrame(&imageFrame)==openni::STATUS_OK) {
                flag |= OPENNI2_IMAGE_FLAG;
                m_has_image_data = TRUE;
            }
        }
        else if (stream!=NULL && stream==depth) {
            if (depth->readFrame(&depthFrame)==openni::STATUS_OK) {
                flag |= OPENNI2_DEPTH_FLAG;
                m_has_depth_data = TRUE;
            }
        }
    }
    return TRUE;
}


BOOL  COpenNi2Device::set_ImageData(void) 
{
    if (image!=NULL) {
//      image->readFrame(&imageFrame);
        if (imageFrame.isValid()) return TRUE;
    }
    return FALSE;
}


BOOL  COpenNi2Device::set_DepthData(void)
{
    if (depth!=NULL) {
        //depth->readFrame(&depthFrame);
        if (depthFrame.isValid()) return TRUE;      
    }
    return FALSE;
}


/// ユーザの検出結果のフレームを読み込む．成功すれば TRUE．
BOOL  COpenNi2Device::set_SceneData(void) 
{
    if (user!=NULL) {
        user->readFrame(&userFrame);
        if (userFrame.isValid()) return TRUE;
    }

    return FALSE;
}



/////////////////////////////////////////////////////////////////////////////////////
// External Support Functions
//

// need ./OpenNI2/Drivers/*.dll
//
Buffer  jbxl::initialize_OpenNI2(void)
{
    Buffer mesg = init_Buffer();

    openni::Status rc = openni::OpenNI::initialize();
    if (rc!=openni::STATUS_OK) {
        mesg = make_Buffer(LMESG);
        copy_s2Buffer("ERROR: jbxl::initializeOpenNI2(): Initialize OpenNI Error!!\n", &mesg);
        cat_s2Buffer (openni::OpenNI::getExtendedError(), &mesg);
        DEBUG_WARN("WARNING: %s", mesg.buf);
    }
    else DEBUG_INFO("INFO: jbxl::initialize_OpenNI2(): initialize OpenNI2");

    return mesg;
}


void  jbxl::shutdown_OpenNI2(void)
{ 
    openni::OpenNI::shutdown();
    DEBUG_INFO("INFO: jbxl::shutdown_OpenNI2(): shutdown OpenNI2");
}


//
Buffer  jbxl::initialize_NiTE2(void)
{
    Buffer mesg = init_Buffer();
    
    nite::Status nc = nite::NiTE::initialize();
    if (nc!=nite::STATUS_OK) {
        mesg = make_Buffer(LMESG);
        copy_s2Buffer("ERROR: jbxl::initializeNiTE2(): Initialize NiTE Error!!\n", &mesg);
        DEBUG_WARN("WARNING: %s", mesg.buf);
    }
    else DEBUG_INFO("INFO: jbxl::initialize_NiTE2(): initialize NiTE2");

    return mesg;
}


void  jbxl::shutdown_NiTE2(void)
{ 
    nite::NiTE::shutdown();
    DEBUG_INFO("INFO: jbxl::shutdown_NiTE2(): shutdown NiTE2");
}

#endif      // ifdef ENABLE_OPENNI2

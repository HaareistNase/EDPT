#ifdef COBRA_OFFLINE_CAMERA
extern "C" __declspec(dllexport) int TestCameraHistory(){
    for(unsigned i=1;i<=12000;++i){
        const auto old=s_camera_now;
        const bool valid= i==1 || i%5!=0;
        const auto expected=valid && s_consecutive_fallback_frames && s_last_true_camera.scaleX>0 ? s_last_true_camera : old;
        s_has_staged_camera=valid;
        s_staged_camera_frame=i;
        s_staged_camera={{1,0,0,float(i%300)*.001f,0,1,0,1.1f,0,0,1,2.2f},1,1.77f,.025f};
        s_staged_was_parse_ok=true;
        bool cut=false;
        commitMainCamera(i,cut);
        if(s_camera_frame!=i || s_camera_now.scaleX!=1)return 1;
        if(valid && memcmp(&s_camera_now,&s_staged_camera,sizeof(old)))return 2;
        if(i>1 && memcmp(&s_camera_previous,&expected,sizeof(old)))return 30000+i;
        const auto current=s_camera_now;
        bool again=!cut;
        commitMainCamera(i,again);
        if(again!=cut || memcmp(&s_camera_now,&current,sizeof(old)))return 4;
    }
    return 0;
}
#endif


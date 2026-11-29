#pragma once

bool LoadMoonTexture(IDirect3DDevice9* d) {
    if(moonTextureAttempted)return moonTexture!=nullptr;
    moonTextureAttempted=true;
    FILE* f=nullptr;
    const std::wstring path=shaderFolder+L"Moon.dds";
    if(_wfopen_s(&f,path.c_str(),L"rb")||!f){Log("Moon: Moon.dds not found");return false;}
    BYTE h[128]{};
    constexpr UINT side=256;
    bool ok=fread(h,1,sizeof(h),f)==sizeof(h)&&U32(h)==0x20534444&&U32(h+4)==124&&
        U32(h+12)==side&&U32(h+16)==side&&U32(h+76)==32&&U32(h+80)==0x41&&
        U32(h+84)==0&&U32(h+88)==32&&U32(h+92)==0xff0000&&U32(h+96)==0xff00&&
        U32(h+100)==0xff&&U32(h+104)==0xff000000;
    std::vector<BYTE> pixels(side*side*4);
    if(ok)ok=fread(pixels.data(),1,pixels.size(),f)==pixels.size()&&fgetc(f)==EOF&&!ferror(f);
    fclose(f);
    if(!ok){Log("Moon: invalid Moon.dds; expected 256x256 A8R8G8B8");return false;}
    if(FAILED(d->CreateTexture(side,side,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&moonTexture,nullptr)))return false;
    D3DLOCKED_RECT lock{};
    if(FAILED(moonTexture->LockRect(0,&lock,nullptr,0))){moonTexture->Release();moonTexture=nullptr;return false;}
    ok=lock.pBits&&lock.Pitch>=static_cast<INT>(side*4);
    if(ok)for(UINT y=0;y<side;++y)memcpy(static_cast<BYTE*>(lock.pBits)+y*lock.Pitch,pixels.data()+y*side*4,side*4);
    if(FAILED(moonTexture->UnlockRect(0)))ok=false;
    if(!ok){moonTexture->Release();moonTexture=nullptr;}
    return ok;
}

void DrawMoonDisc(IDirect3DDevice9* d) {
    if(!cfg.enabled||!cfg.moonEnabled||!cfg.moonDisc||cfg.testTint||!MainTarget()||moonTargets.count(targetIdentity))return;
    const float factor=NativeTOD::MoonFactor();
    if(factor<=.001f)return;
    const ViewReference* view=nullptr;
    for(const auto& ref:references)if(ref.target==targetIdentity&&ref.frame==frameIndex&&ref.width==targetWidth&&ref.height==targetHeight&&(!view||ref.hits>view->hits))view=&ref;
    if(!view)return;
    float dir[3]{},nx=0,ny=0;
    MoonMath::Direction(cfg.moonAzimuth,cfg.moonElevation,dir);
    if(!MoonMath::Project(view->vp,dir,nx,ny))return;
    D3DVIEWPORT9 vp{};
    if(FAILED(d->GetViewport(&vp))||vp.Width!=targetWidth||vp.Height!=targetHeight)return;
    // A tangent at the moon direction gives a size in angular rather than world units.
    constexpr float radians=.017453292519943295f;
    float a=cfg.moonAzimuth*radians,e=cfg.moonElevation*radians;
    float right[3]{-sinf(a),cosf(a),0.f},up[3]{-sinf(e)*cosf(a),-sinf(e)*sinf(a),cosf(e)};
    float t=tanf(2.f*cfg.moonSize*radians),rdir[3],udir[3],rx,ry,ux,uy;
    for(int k=0;k<3;++k){rdir[k]=dir[k]+right[k]*t;udir[k]=dir[k]+up[k]*t;}
    if(!MoonMath::Project(view->vp,rdir,rx,ry)||!MoonMath::Project(view->vp,udir,ux,uy))return;
    float rw=hypotf((rx-nx)*vp.Width*.5f,(ry-ny)*vp.Height*.5f);
    float uh=hypotf((ux-nx)*vp.Width*.5f,(uy-ny)*vp.Height*.5f);
    float radius=std::clamp((rw+uh)*.5f,1.f,static_cast<float>(vp.Height)*.25f);
    float extent=radius*3.f;
    float x=vp.X+(nx+1)*vp.Width*.5f-.5f,y=vp.Y+(1-ny)*vp.Height*.5f-.5f;
    if(x+extent<vp.X||x-extent>vp.X+vp.Width||y+extent<vp.Y||y-extent>vp.Y+vp.Height)return;
    IDirect3DSurface9* depth=nullptr;
    if(FAILED(d->GetDepthStencilSurface(&depth))||!depth)return;
    depth->Release();
    Compile(d);
    if(!moonPS||!LoadMoonTexture(d))return;
    IDirect3DStateBlock9* state=nullptr;
    if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state))||!state)return;
    if(FAILED(state->Capture())){state->Release();return;}
    struct Vertex {float x,y,z,rhw,u,v;};
    float z=std::max(vp.MinZ,vp.MaxZ-.000002f);
    Vertex quad[]{{x-extent,y-extent,z,1,0,0},{x+extent,y-extent,z,1,1,0},{x-extent,y+extent,z,1,0,1},{x+extent,y+extent,z,1,1,1}};
    const float color[4]{cfg.moonRGB[0],cfg.moonRGB[1],cfg.moonRGB[2],factor};
    const float strength[4]{cfg.moonDiscBrightness,cfg.moonHalo,0,0};
    bool ok=SUCCEEDED(d->SetVertexShader(nullptr))&&SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1))&&SUCCEEDED(d->SetPixelShader(moonPS))&&
        SUCCEEDED(d->SetTexture(0,moonTexture))&&SUCCEEDED(d->SetPixelShaderConstantF(0,color,1))&&SUCCEEDED(d->SetPixelShaderConstantF(1,strength,1));
    auto rs=[&](D3DRENDERSTATETYPE type,DWORD value){if(FAILED(d->SetRenderState(type,value)))ok=false;};
    auto ss=[&](D3DSAMPLERSTATETYPE type,DWORD value){if(FAILED(d->SetSamplerState(0,type,value)))ok=false;};
    rs(D3DRS_ZENABLE,D3DZB_TRUE);rs(D3DRS_ZWRITEENABLE,FALSE);rs(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    rs(D3DRS_ALPHABLENDENABLE,TRUE);rs(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);rs(D3DRS_SRCBLEND,D3DBLEND_ONE);rs(D3DRS_DESTBLEND,D3DBLEND_ONE);rs(D3DRS_BLENDOP,D3DBLENDOP_ADD);
    rs(D3DRS_ALPHATESTENABLE,FALSE);rs(D3DRS_STENCILENABLE,FALSE);rs(D3DRS_FOGENABLE,FALSE);rs(D3DRS_CULLMODE,D3DCULL_NONE);rs(D3DRS_SCISSORTESTENABLE,FALSE);rs(D3DRS_COLORWRITEENABLE,7);
    rs(D3DRS_DEPTHBIAS,0);rs(D3DRS_SLOPESCALEDEPTHBIAS,0);
    ss(D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);ss(D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);ss(D3DSAMP_MINFILTER,D3DTEXF_LINEAR);ss(D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);ss(D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    if(ok&&SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))))moonTargets.insert(targetIdentity);
    state->Apply();state->Release();
}

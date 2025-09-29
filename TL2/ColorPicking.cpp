#include "pch.h"
#include "ColorPicking.h"
#include "StaticMeshComponent.h"
#include "StaticMeshActor.h"
#include "StaticMesh.h"
#include "Shader.h"
#include "SceneComponent.h"
#include "FViewport.h"
#include "CameraActor.h"
#include "Renderer.h"
#include "World.h"

FColorPickResources GColorPick;

UColorPicking::UColorPicking() {}
UColorPicking::~UColorPicking() {}

void UColorPicking::CreateColorPickResources(ID3D11Device* Device, UINT W, UINT H)
{
    GColorPick.Width = W;
    GColorPick.Height = H;

    // --- ColorID 텍스처 (R32_UINT) ---
    D3D11_TEXTURE2D_DESC td{};
    td.Width = W; td.Height = H;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32_UINT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    Device->CreateTexture2D(&td, nullptr, &GColorPick.ColorIDTex);
    // RTVDesc를 명시적으로 UINT로
    D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
    rtvDesc.Format = td.Format; // DXGI_FORMAT_R32_UINT
    rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    rtvDesc.Texture2D.MipSlice = 0;
    Device->CreateRenderTargetView(GColorPick.ColorIDTex, &rtvDesc, &GColorPick.ColorIDRTV);

    // SRVDesc도 명시
    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
    srvDesc.Format = td.Format; // DXGI_FORMAT_R32_UINT
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = 1;
    Device->CreateShaderResourceView(GColorPick.ColorIDTex, &srvDesc, &GColorPick.ColorIDSRV);

    // Staging 텍스처 (CPU read)
    td.BindFlags = 0;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Device->CreateTexture2D(&td, nullptr, &GColorPick.StagingTex);

    // --- 컬러피킹 셰이더 ---
    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    D3DCompileFromFile(L"ColorPickingShader.hlsl", nullptr, nullptr, "mainVS", "vs_5_0", 0, 0, &vsBlob, nullptr);
    D3DCompileFromFile(L"ColorPickingShader.hlsl", nullptr, nullptr, "mainPS", "ps_5_0", 0, 0, &psBlob, nullptr);
    Device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &GColorPick.VS);
    Device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &GColorPick.PS);

    // 입력 레이아웃 (엔진의 정점 포맷과 정확히 일치)
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },  // FLOAT3로 수정
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },  // offset 24로 수정
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0 },  // offset 40으로 수정
    };
    Device->CreateInputLayout(layout, ARRAYSIZE(layout), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &GColorPick.InputLayout);
    vsBlob->Release();
    psBlob->Release();

    // PerObjectCB (b2)
    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(uint32_t) * 4;
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    Device->CreateBuffer(&cbd, nullptr, &GColorPick.PerObjectCB);

    // 파이프라인 상태
    D3D11_RASTERIZER_DESC rsDesc{};
    rsDesc.FillMode = D3D11_FILL_SOLID;
    rsDesc.CullMode = D3D11_CULL_BACK;
    rsDesc.DepthClipEnable = TRUE;
    Device->CreateRasterizerState(&rsDesc, &GColorPick.RS);

    D3D11_DEPTH_STENCIL_DESC dsDesc{};
    dsDesc.DepthEnable = TRUE;  // 깊이 테스트 활성화 (3D 객체 올바른 렌더링)
    dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
    Device->CreateDepthStencilState(&dsDesc, &GColorPick.DSS);

    D3D11_BLEND_DESC blendDesc{};
    blendDesc.RenderTarget[0].BlendEnable = FALSE;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    Device->CreateBlendState(&blendDesc, &GColorPick.BS);

    // --- 디버그 셰이더(풀스크린) ---
    ID3DBlob* dbgVS = nullptr;
    ID3DBlob* dbgPS = nullptr;
    ID3DBlob* errorBlob = nullptr;

    HRESULT hr = D3DCompileFromFile(L"ColorPickDebug.hlsl", nullptr, nullptr, "mainVS", "vs_5_0", 0, 0, &dbgVS, &errorBlob);
    if (FAILED(hr)) {
        if (errorBlob) {
            UE_LOG("ColorPickDebug VS compile error: %s", (char*)errorBlob->GetBufferPointer());
            errorBlob->Release();
        }
        return;
    }

    hr = D3DCompileFromFile(L"ColorPickDebug.hlsl", nullptr, nullptr, "mainPS", "ps_5_0", 0, 0, &dbgPS, &errorBlob);
    if (FAILED(hr)) {
        if (errorBlob) {
            UE_LOG("ColorPickDebug PS compile error: %s", (char*)errorBlob->GetBufferPointer());
            errorBlob->Release();
        }
        dbgVS->Release();
        return;
    }

    Device->CreateVertexShader(dbgVS->GetBufferPointer(), dbgVS->GetBufferSize(), nullptr, &GColorPick.DebugVS);
    Device->CreatePixelShader(dbgPS->GetBufferPointer(), dbgPS->GetBufferSize(), nullptr, &GColorPick.DebugPS);
    UE_LOG("ColorPickDebug shaders compiled successfully");
    dbgVS->Release(); dbgPS->Release();

    // 디버그 샘플러 (Point clamp)
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    Device->CreateSamplerState(&sd, &GColorPick.DebugPointSampler);

    // 디버그 Viewport CB (b0)
    D3D11_BUFFER_DESC vpcb{};
    vpcb.ByteWidth = 16;
    vpcb.Usage = D3D11_USAGE_DYNAMIC;
    vpcb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    vpcb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    Device->CreateBuffer(&vpcb, nullptr, &GColorPick.DebugViewportCB);
}

void UColorPicking::ResizeColorPickResources(ID3D11Device* Device, UINT W, UINT H)
{
    DestroyColorPickResources();
    CreateColorPickResources(Device, W, H);
}

void UColorPicking::DestroyColorPickResources()
{
    auto r = [&](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    r(GColorPick.ColorIDTex); r(GColorPick.ColorIDRTV); r(GColorPick.ColorIDSRV); r(GColorPick.StagingTex);
    r(GColorPick.VS); r(GColorPick.PS); r(GColorPick.InputLayout);
    r(GColorPick.PerObjectCB); r(GColorPick.RS); r(GColorPick.DSS); r(GColorPick.BS);
    r(GColorPick.DebugVS); r(GColorPick.DebugPS); r(GColorPick.DebugPointSampler); r(GColorPick.DebugViewportCB);
    GColorPick.Width = GColorPick.Height = 0;
}

// ───────────────────────────────── Color Pick Pass ─────────────────────────────────
void UColorPicking::BeginColorPickPass(ID3D11DeviceContext* DC, ID3D11DepthStencilView* DSV)
{
    // 깊이 테스트를 위해 DSV 사용
    DC->OMSetRenderTargets(1, &GColorPick.ColorIDRTV, DSV);

    const float clear[4] = { 0,0,0,0 };
    DC->ClearRenderTargetView(GColorPick.ColorIDRTV, clear);
    if (DSV)
    {
        DC->ClearDepthStencilView(DSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    }

    DC->RSSetState(GColorPick.RS);
    DC->OMSetDepthStencilState(GColorPick.DSS, 0);
    float bf[4] = { 0,0,0,0 };
    DC->OMSetBlendState(GColorPick.BS, bf, 0xffffffff);

    DC->VSSetShader(GColorPick.VS, nullptr, 0);
    DC->PSSetShader(GColorPick.PS, nullptr, 0);
    DC->IASetInputLayout(GColorPick.InputLayout);

    // 컬러피킹 타깃 크기에 맞춘 뷰포트
    D3D11_VIEWPORT vp{};
    vp.MinDepth = 0.0f; vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0; vp.TopLeftY = 0;
    vp.Width = static_cast<float>(GColorPick.Width);
    vp.Height = static_cast<float>(GColorPick.Height);
    DC->RSSetViewports(1, &vp);
}

void UColorPicking::EndColorPickPass(ID3D11DeviceContext* DC)
{
    ID3D11RenderTargetView* nullRTV[1] = { nullptr };
    DC->OMSetRenderTargets(1, nullRTV, nullptr);
}

// ─────────────────────────────── Draw One Actor ───────────────────────────────
void UColorPicking::RenderActorForColorPicking(ID3D11DeviceContext* DC, AActor* Actor)
{
    if (!Actor || !Actor->IsActorVisible()) return;

    UStaticMeshComponent* SMC = nullptr;

    if (auto* SMA = Cast<AStaticMeshActor>(Actor)) {
        SMC = SMA->GetStaticMeshComponent();
    }
    else {
        for (USceneComponent* Comp : Actor->GetComponents()) {
            if (auto* C = Cast<UStaticMeshComponent>(Comp)) { SMC = C; break; }
        }
    }
    if (!SMC || !SMC->GetStaticMesh()) return;

    // UUID → b2 (VS/PS 둘 다!)
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(DC->Map(GColorPick.PerObjectCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* u = reinterpret_cast<uint32_t*>(mapped.pData);
        u[0] = Actor->UUID; u[1] = u[2] = u[3] = 0;
        DC->Unmap(GColorPick.PerObjectCB, 0);
    }
    DC->VSSetConstantBuffers(2, 1, &GColorPick.PerObjectCB);
    DC->PSSetConstantBuffers(2, 1, &GColorPick.PerObjectCB);

    // 메시 드로우
    UStaticMesh* Mesh = SMC->GetStaticMesh();
    UINT stride = 48; // POSITION(12) + NORMAL(12) + COLOR(16) + TEXCOORD(8) = 48 bytes
    UINT offset = 0;
    ID3D11Buffer* VB = Mesh->GetVertexBuffer();
    ID3D11Buffer* IB = Mesh->GetIndexBuffer();

    DC->IASetVertexBuffers(0, 1, &VB, &stride, &offset);
    DC->IASetIndexBuffer(IB, DXGI_FORMAT_R32_UINT, 0);
    DC->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    DC->DrawIndexed(Mesh->GetIndexCount(), 0, 0);
}

void UColorPicking::RenderActorForColorPicking(ID3D11DeviceContext* DC, AActor* Actor, ACameraActor* Camera, FViewport* Viewport)
{
    if (!Actor || !Camera) return;

    float aspect = (float)Viewport->GetSizeX() / (float)Viewport->GetSizeY();
    FMatrix View = Camera->GetViewMatrix();
    FMatrix Proj = Camera->GetProjectionMatrix(aspect, Viewport);
    FMatrix Model = Actor->GetActorTransform().ToMatrixWithScaleLocalXYZ();

    // b0,b1 업데이트는 엔진 RHI를 통해
    UWorld::GetInstance().GetRenderer()->GetRHIDevice()->UpdateConstantBuffers(Model, View, Proj);

    // 실제 드로우
    RenderActorForColorPicking(DC, Actor);
}

// ───────────────────────────── Frame One-shot Pass ─────────────────────────────
void UColorPicking::RenderColorIDPass(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors)
{
    BeginColorPickPass(DC, DSV);

    // b1(View/Proj) 갱신
     
    

    for (AActor* A : Actors) {
        if (!A || !A->IsActorVisible()) continue;
        const FMatrix Model = A->GetActorTransform().ToMatrixWithScaleLocalXYZ();
        UWorld::GetInstance().GetRenderer()->GetRHIDevice()->UpdateConstantBuffers(Model,View, Proj);
        RenderActorForColorPicking(DC, A);
    }

    EndColorPickPass(DC);
}

// ───────────────────────────── Readback ─────────────────────────────
bool UColorPicking::ReadColorUUIDAt(ID3D11DeviceContext* DC, int X, int Y, uint32_t& OutUUID)
{
    if (!GColorPick.StagingTex) return false;
    if (X < 0 || Y < 0 || (UINT)X >= GColorPick.Width || (UINT)Y >= GColorPick.Height) return false;

    DC->CopyResource(GColorPick.StagingTex, GColorPick.ColorIDTex);

    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(DC->Map(GColorPick.StagingTex, 0, D3D11_MAP_READ, 0, &m))) return false;

    const uint8_t* base = static_cast<const uint8_t*>(m.pData);
    const uint32_t* row = reinterpret_cast<const uint32_t*>(base + Y * m.RowPitch);
    OutUUID = row[X];

    DC->Unmap(GColorPick.StagingTex, 0);
    return true;
}

// ───────────────────────────── Utils ─────────────────────────────
AActor* UColorPicking::GetActorByUUID(const TArray<AActor*>& Actors, uint32_t UUID)
{
    if (UUID == 0) return nullptr;
    for (AActor* A : Actors) if (A && A->UUID == UUID) return A;
    return nullptr;
}

AActor* UColorPicking::PerformColorPicking(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors,
    int MouseX, int MouseY)
{
    RenderColorIDPass(DC, DSV, View, Proj, Actors);

    uint32_t UUID = 0;
    if (!ReadColorUUIDAt(DC, MouseX, MouseY, UUID)) return nullptr;
    return GetActorByUUID(Actors, UUID);
}

// ───────────────────────────── Debug Present ─────────────────────────────
void UColorPicking::PresentColorPickingResult(ID3D11DeviceContext* DC, ID3D11RenderTargetView* MainRTV)
{
    if (!MainRTV)
    {
        UE_LOG("PresentColorPickingResult: MainRTV is null");
        return;
    }

    UE_LOG("PresentColorPickingResult: Starting render");

    // RTV 정보 확인
    ID3D11Resource* rtvResource = nullptr;
    MainRTV->GetResource(&rtvResource);
    if (rtvResource) {
        D3D11_RESOURCE_DIMENSION dim;
        rtvResource->GetType(&dim);
        UE_LOG("PresentColorPickingResult: RTV resource type = %d", (int)dim);
        rtvResource->Release();
    }

    // 현재 바인딩된 RTV 확인
    ID3D11RenderTargetView* currentRTV = nullptr;
    ID3D11DepthStencilView* currentDSV = nullptr;
    DC->OMGetRenderTargets(1, &currentRTV, &currentDSV);
    UE_LOG("PresentColorPickingResult: Current RTV = %p, Target RTV = %p", currentRTV, MainRTV);
    if (currentRTV) currentRTV->Release();
    if (currentDSV) currentDSV->Release();
    float red[4] = { 1.0f, 0.0f, 0.0f, 1.0f };
    // RTV 바인딩 강제
    DC->OMSetRenderTargets(1, &MainRTV, nullptr);

    UE_LOG("PresentColorPickingResult: Setting up fullscreen triangle");

    // 리소스 체크는 여기서
    if (!GColorPick.ColorIDSRV || !GColorPick.DebugVS || !GColorPick.DebugPS)
    {
        UE_LOG("PresentColorPickingResult: Missing shader resources - using red clear only");
        return;
    }

    // 메인 렌더 타겟으로 전환
    DC->OMSetRenderTargets(1, &MainRTV, nullptr);

    // 뷰포트 설정
    D3D11_VIEWPORT vp{};
    vp.Width = (float)GColorPick.Width;
    vp.Height = (float)GColorPick.Height;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    DC->RSSetViewports(1, &vp);

    // 렌더 상태 초기화
    DC->IASetInputLayout(nullptr);
    DC->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    DC->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
    DC->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 셰이더 설정
    DC->VSSetShader(GColorPick.DebugVS, nullptr, 0);
    DC->PSSetShader(GColorPick.DebugPS, nullptr, 0);

    // 뷰포트 상수 버퍼 업데이트
    D3D11_MAPPED_SUBRESOURCE m{};
    if (SUCCEEDED(DC->Map(GColorPick.DebugViewportCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        uint32_t* p = (uint32_t*)m.pData;
        p[0] = GColorPick.Width;
        p[1] = GColorPick.Height;
        p[2] = p[3] = 0;
        DC->Unmap(GColorPick.DebugViewportCB, 0);
    }
    DC->VSSetConstantBuffers(0, 1, &GColorPick.DebugViewportCB);
    DC->PSSetConstantBuffers(0, 1, &GColorPick.DebugViewportCB);

    // 텍스처와 샘플러 바인딩
    DC->PSSetShaderResources(0, 1, &GColorPick.ColorIDSRV);
    DC->PSSetSamplers(0, 1, &GColorPick.DebugPointSampler);

    // 렌더 상태 설정 (중요!)
    DC->RSSetState(nullptr); // 기본 rasterizer state
    DC->OMSetDepthStencilState(nullptr, 0); // 깊이 테스트 비활성화
    DC->OMSetBlendState(nullptr, nullptr, 0xffffffff); // 기본 블렌드 상태

    // 풀스크린 트라이앵글 그리기
    DC->Draw(3, 0);

    // 리소스 언바인딩
    ID3D11ShaderResourceView* nullSRV[1] = { nullptr };
    DC->PSSetShaderResources(0, 1, nullSRV);

    UE_LOG("PresentColorPickingResult: Rendered fullscreen triangle with ColorID texture");
}

#include "pch.h"
#include "ColorPicking.h"
#include "StaticMeshComponent.h"
#include "StaticMeshActor.h"
#include "Shader.h"
#include "SceneComponent.h"

FColorPickResources GColorPick;

void CreateColorPickResources(ID3D11Device* Device, UINT W, UINT H)
{
    GColorPick.Width = W;
    GColorPick.Height = H;

    // ColorID 텍스처 (R32_UINT)
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = W; td.Height = H;
    td.MipLevels = 1; td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R32_UINT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    Device->CreateTexture2D(&td, nullptr, &GColorPick.ColorIDTex);
    Device->CreateRenderTargetView(GColorPick.ColorIDTex, nullptr, &GColorPick.ColorIDRTV);
    Device->CreateShaderResourceView(GColorPick.ColorIDTex, nullptr, &GColorPick.ColorIDSRV);

    // Staging 텍스처 (CPU read)
    td.BindFlags = 0;
    td.Usage = D3D11_USAGE_STAGING;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Device->CreateTexture2D(&td, nullptr, &GColorPick.StagingTex);

    // 셰이더 컴파일 및 생성
    std::wstring shaderPath = L"ColorPickingShader.hlsl";

    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    ID3DBlob* errorBlob = nullptr;

    HRESULT hr = D3DCompileFromFile(shaderPath.c_str(), nullptr, nullptr, "mainVS", "vs_5_0", 0, 0, &vsBlob, &errorBlob);
    if (FAILED(hr))
    {
        if (errorBlob)
        {
            OutputDebugStringA((char*)errorBlob->GetBufferPointer());
            errorBlob->Release();
        }
        return;
    }

    hr = D3DCompileFromFile(shaderPath.c_str(), nullptr, nullptr, "mainPS", "ps_5_0", 0, 0, &psBlob, &errorBlob);
    if (FAILED(hr))
    {
        if (errorBlob)
        {
            OutputDebugStringA((char*)errorBlob->GetBufferPointer());
            errorBlob->Release();
        }
        vsBlob->Release();
        return;
    }

    Device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &GColorPick.VS);
    Device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &GColorPick.PS);

    // 입력 레이아웃 생성
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "NORMAL", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0 }
    };

    Device->CreateInputLayout(layout, ARRAYSIZE(layout), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &GColorPick.InputLayout);

    vsBlob->Release();
    psBlob->Release();

    // 상수 버퍼 생성 (ObjectID용)
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = sizeof(uint32_t) * 4; // 16바이트 정렬을 위해 4개 요소
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    Device->CreateBuffer(&bd, nullptr, &GColorPick.PerObjectCB);

    // 렌더 상태 생성
    D3D11_RASTERIZER_DESC rsDesc = {};
    rsDesc.FillMode = D3D11_FILL_SOLID;
    rsDesc.CullMode = D3D11_CULL_BACK;
    rsDesc.FrontCounterClockwise = FALSE;
    rsDesc.DepthBias = 0;
    rsDesc.DepthBiasClamp = 0.0f;
    rsDesc.SlopeScaledDepthBias = 0.0f;
    rsDesc.DepthClipEnable = TRUE;
    rsDesc.ScissorEnable = FALSE;
    rsDesc.MultisampleEnable = FALSE;
    rsDesc.AntialiasedLineEnable = FALSE;
    Device->CreateRasterizerState(&rsDesc, &GColorPick.RS);

    // 깊이 스텐실 상태 생성
    D3D11_DEPTH_STENCIL_DESC dsDesc = {};
    dsDesc.DepthEnable = TRUE;
    dsDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dsDesc.DepthFunc = D3D11_COMPARISON_LESS;
    dsDesc.StencilEnable = FALSE;
    Device->CreateDepthStencilState(&dsDesc, &GColorPick.DSS);

    // 블렌드 상태 생성 (블렌딩 비활성화)
    D3D11_BLEND_DESC blendDesc = {};
    blendDesc.RenderTarget[0].BlendEnable = FALSE;
    blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    Device->CreateBlendState(&blendDesc, &GColorPick.BS);
}

void ResizeColorPickResources(ID3D11Device* Device, UINT W, UINT H)
{
    DestroyColorPickResources();
    CreateColorPickResources(Device, W, H);
}

void DestroyColorPickResources()
{
    auto r = [&](auto*& p) { if (p) { p->Release(); p = nullptr; } };
    r(GColorPick.ColorIDTex);
    r(GColorPick.ColorIDRTV);
    r(GColorPick.ColorIDSRV);
    r(GColorPick.StagingTex);
    r(GColorPick.VS);
    r(GColorPick.PS);
    r(GColorPick.InputLayout);
    r(GColorPick.PerObjectCB);
    r(GColorPick.RS);
    r(GColorPick.DSS);
    r(GColorPick.BS);
    GColorPick.Width = GColorPick.Height = 0;
}

void RenderColorIDPass(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors)
{
    float clear[4] = { 0,0,0,0 };
    DC->OMSetRenderTargets(1, &GColorPick.ColorIDRTV, DSV);
    DC->ClearRenderTargetView(GColorPick.ColorIDRTV, clear);
    DC->ClearDepthStencilView(DSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    // 렌더 상태 설정
    DC->RSSetState(GColorPick.RS);
    DC->OMSetDepthStencilState(GColorPick.DSS, 0);
    float blendFactor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    DC->OMSetBlendState(GColorPick.BS, blendFactor, 0xffffffff);

    // 셰이더 바인딩
    DC->VSSetShader(GColorPick.VS, nullptr, 0);
    DC->PSSetShader(GColorPick.PS, nullptr, 0);
    DC->IASetInputLayout(GColorPick.InputLayout);

    // View/Projection 상수 버퍼 설정 (기존 시스템 사용)
    // TODO: 기존 RHI 시스템의 상수버퍼를 사용하거나 별도로 생성 필요

    for (AActor* Actor : Actors)
    {
        if (!Actor || !Actor->IsActorVisible()) continue;

        // StaticMeshComponent 찾기
        UStaticMeshComponent* StaticMeshComp = nullptr;

        // AStaticMeshActor인지 먼저 확인
        if (auto* StaticMeshActor = Cast<AStaticMeshActor>(Actor))
        {
            StaticMeshComp = StaticMeshActor->GetStaticMeshComponent();
        }
        else
        {
            // 일반 Actor의 컴포넌트에서 StaticMeshComponent 찾기
            for (USceneComponent* Component : Actor->GetComponents())
            {
                if (auto* SMC = Cast<UStaticMeshComponent>(Component))
                {
                    StaticMeshComp = SMC;
                    break;
                }
            }
        }

        if (!StaticMeshComp || !StaticMeshComp->GetStaticMesh())
        {
            continue;
        }

        // Object UUID 상수 버퍼 업데이트
        uint32_t actorUUID = Actor->UUID;
        D3D11_MAPPED_SUBRESOURCE mappedResource;
        if (SUCCEEDED(DC->Map(GColorPick.PerObjectCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource)))
        {
            uint32_t* data = reinterpret_cast<uint32_t*>(mappedResource.pData);
            data[0] = actorUUID;
            data[1] = data[2] = data[3] = 0; // 패딩
            DC->Unmap(GColorPick.PerObjectCB, 0);
        }

        // 상수 버퍼 바인딩
        DC->VSSetConstantBuffers(2, 1, &GColorPick.PerObjectCB); // b2 슬롯

        // 월드 매트릭스 설정 (기존 RHI 시스템 사용)
        FMatrix WorldMatrix = Actor->GetWorldMatrix();
        // TODO: 기존 RHI 시스템의 모델 CB 업데이트 함수 호출 필요

        // 메시 렌더링
        UStaticMesh* StaticMesh = StaticMeshComp->GetStaticMesh();

        UINT stride = sizeof(FVertexPositionColorTexturNormal);
        UINT offset = 0;
        ID3D11Buffer* VertexBuffer = StaticMesh->GetVertexBuffer();
        ID3D11Buffer* IndexBuffer = StaticMesh->GetIndexBuffer();

        DC->IASetVertexBuffers(0, 1, &VertexBuffer, &stride, &offset);
        DC->IASetIndexBuffer(IndexBuffer, DXGI_FORMAT_R32_UINT, 0);
        DC->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        DC->DrawIndexed(StaticMesh->GetIndexCount(), 0, 0);
    }
}

bool ReadColorUUIDAt(ID3D11DeviceContext* DC, int X, int Y, uint32_t& OutUUID)
{
    if (!GColorPick.StagingTex) return false;
    if (X < 0 || Y < 0 || (UINT)X >= GColorPick.Width || (UINT)Y >= GColorPick.Height)
        return false;

    DC->CopyResource(GColorPick.StagingTex, GColorPick.ColorIDTex);

    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(DC->Map(GColorPick.StagingTex, 0, D3D11_MAP_READ, 0, &m)))
        return false;

    auto* row = reinterpret_cast<const uint32_t*>((const uint8_t*)m.pData + Y * m.RowPitch);
    OutUUID = row[X];
    DC->Unmap(GColorPick.StagingTex, 0);

    return true;
}

AActor* GetActorByUUID(const TArray<AActor*>& Actors, uint32_t UUID)
{
    if (UUID == 0) return nullptr; // UUID 0은 무효

    // UUID로 Actor 검색
    for (AActor* Actor : Actors)
    {
        if (Actor && Actor->UUID == UUID)
        {
            return Actor;
        }
    }

    return nullptr; // 찾지 못함
}

AActor* PerformColorPicking(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors,
    int MouseX,
    int MouseY)
{
    // 컬러 UUID 패스 렌더링
    RenderColorIDPass(DC, DSV, View, Proj, Actors);

    // 마우스 위치의 UUID 읽기
    uint32_t ActorUUID = 0;
    if (!ReadColorUUIDAt(DC, MouseX, MouseY, ActorUUID))
        return nullptr;

    // UUID로 Actor 찾기
    return GetActorByUUID(Actors, ActorUUID);
}

// 컬러피킹 렌더 상태 설정
void SetColorPickingRenderState(ID3D11DeviceContext* DC)
{
    // 컬러피킹 전용 렌더 타겟 설정
    float clear[4] = { 0,0,0,0 };
    DC->OMSetRenderTargets(1, &GColorPick.ColorIDRTV, nullptr); // DSV는 외부에서 설정
    DC->ClearRenderTargetView(GColorPick.ColorIDRTV, clear);

    // 렌더 상태 설정
    DC->RSSetState(GColorPick.RS);
    DC->OMSetDepthStencilState(GColorPick.DSS, 0);
    float blendFactor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    DC->OMSetBlendState(GColorPick.BS, blendFactor, 0xffffffff);

    // 셰이더 바인딩
    DC->VSSetShader(GColorPick.VS, nullptr, 0);
    DC->PSSetShader(GColorPick.PS, nullptr, 0);
    DC->IASetInputLayout(GColorPick.InputLayout);
}

// 개별 Actor의 컬러피킹 렌더링
void RenderActorForColorPicking(ID3D11DeviceContext* DC, AActor* Actor)
{
    if (!Actor || !Actor->IsActorVisible()) return;

    // StaticMeshComponent 찾기
    UStaticMeshComponent* StaticMeshComp = nullptr;
    if (auto* StaticMeshActor = Cast<AStaticMeshActor>(Actor))
    {
        StaticMeshComp = StaticMeshActor->GetStaticMeshComponent();
    }
    else
    {
        for (USceneComponent* Component : Actor->GetComponents())
        {
            if (auto* SMC = Cast<UStaticMeshComponent>(Component))
            {
                StaticMeshComp = SMC;
                break;
            }
        }
    }

    if (!StaticMeshComp || !StaticMeshComp->GetStaticMesh()) return;

    // Object UUID 상수 버퍼 업데이트
    uint32_t actorUUID = Actor->UUID;
    D3D11_MAPPED_SUBRESOURCE mappedResource;
    if (SUCCEEDED(DC->Map(GColorPick.PerObjectCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource)))
    {
        uint32_t* data = reinterpret_cast<uint32_t*>(mappedResource.pData);
        data[0] = actorUUID;
        data[1] = data[2] = data[3] = 0;
        DC->Unmap(GColorPick.PerObjectCB, 0);
    }

    // 상수 버퍼 바인딩
    DC->VSSetConstantBuffers(2, 1, &GColorPick.PerObjectCB);

    // 메시 렌더링
    UStaticMesh* StaticMesh = StaticMeshComp->GetStaticMesh();
    UINT stride = sizeof(FVertexPositionColorTexturNormal);
    UINT offset = 0;
    ID3D11Buffer* VertexBuffer = StaticMesh->GetVertexBuffer();
    ID3D11Buffer* IndexBuffer = StaticMesh->GetIndexBuffer();

    DC->IASetVertexBuffers(0, 1, &VertexBuffer, &stride, &offset);
    DC->IASetIndexBuffer(IndexBuffer, DXGI_FORMAT_R32_UINT, 0);
    DC->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    DC->DrawIndexed(StaticMesh->GetIndexCount(), 0, 0);
}

// 원래 렌더 상태 복원 (필요시 구현)
void RestoreOriginalRenderState(ID3D11DeviceContext* DC)
{
    // 기존 렌더 타겟 복원은 외부에서 처리
    // 필요한 상태 복원 로직 추가 가능
}

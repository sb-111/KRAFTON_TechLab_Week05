#pragma once
#include <d3d11.h>
#include "Vector.h"
#include "UEContainer.h"
#include "Actor.h"

// 컬러피킹 전용 GPU 리소스
struct FColorPickResources
{
    // 기본 리소스
    ID3D11Texture2D* ColorIDTex = nullptr;
    ID3D11RenderTargetView* ColorIDRTV = nullptr;
    ID3D11ShaderResourceView* ColorIDSRV = nullptr;
    ID3D11Texture2D* StagingTex = nullptr;

    ID3D11VertexShader* VS = nullptr;
    ID3D11PixelShader* PS = nullptr;
    ID3D11InputLayout* InputLayout = nullptr;

    ID3D11Buffer* PerObjectCB = nullptr; // { uint ObjectUUID; }

    ID3D11RasterizerState* RS = nullptr;
    ID3D11DepthStencilState* DSS = nullptr;
    ID3D11BlendState* BS = nullptr;

    UINT Width = 0, Height = 0;

    // 디버그 풀스크린 패스
    ID3D11VertexShader* DebugVS = nullptr;
    ID3D11PixelShader* DebugPS = nullptr;
    ID3D11SamplerState* DebugPointSampler = nullptr;
    ID3D11Buffer* DebugViewportCB = nullptr;
};
extern FColorPickResources GColorPick;

class UColorPicking : public UObject
{
public:
    DECLARE_CLASS(UColorPicking, UObject)
    UColorPicking();
    ~UColorPicking() override;

    // 리소스 관리
    void CreateColorPickResources(ID3D11Device* Device, UINT Width, UINT Height);
    void ResizeColorPickResources(ID3D11Device* Device, UINT Width, UINT Height);
    void DestroyColorPickResources();

    // === 기본 피킹 방식 ===
    void RenderColorIDPass(ID3D11DeviceContext* DC,
        ID3D11DepthStencilView* DSV,
        const FMatrix& View,
        const FMatrix& Proj,
        const TArray<AActor*>& Actors);

    AActor* PerformColorPicking(ID3D11DeviceContext* DC,
        ID3D11DepthStencilView* DSV,
        const FMatrix& View,
        const FMatrix& Proj,
        const TArray<AActor*>& Actors,
        int MouseX, int MouseY);

    // === 루프 통합용 ===
    void BeginColorPickPass(ID3D11DeviceContext* DC, ID3D11DepthStencilView* DSV);
    void EndColorPickPass(ID3D11DeviceContext* DC);

    void SetColorPickingRenderState(ID3D11DeviceContext* DC);
    void RestoreOriginalRenderState(ID3D11DeviceContext* DC);

    void RenderActorForColorPicking(ID3D11DeviceContext* DC, AActor* Actor);
    void RenderActorForColorPicking(ID3D11DeviceContext* DC,
        AActor* Actor, ACameraActor* Camera, FViewport* Viewport);

    // === 디버그 표시 ===
    void PresentColorPickingResult(ID3D11DeviceContext* DC, ID3D11RenderTargetView* MainRTV);

    // === 유틸 ===
    bool ReadColorUUIDAt(ID3D11DeviceContext* DC, int X, int Y, uint32_t& OutUUID);
    AActor* GetActorByUUID(const TArray<AActor*>& Actors, uint32_t UUID);
};

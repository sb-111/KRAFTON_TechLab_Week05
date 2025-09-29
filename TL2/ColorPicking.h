#pragma once
#include <d3d11.h>
#include "Vector.h"
#include "UEContainer.h"
#include "Actor.h"

/*
사용 예시:

1. 초기화 (엔진 시작 시)
   CreateColorPickResources(Device, ScreenWidth, ScreenHeight);

2. 리사이즈 시
   ResizeColorPickResources(Device, NewWidth, NewHeight);

3. 방법 A: 간단한 컬러피킹 (기존 방식)
   AActor* ClickedActor = PerformColorPicking(
       DeviceContext, DepthStencilView, ViewMatrix, ProjMatrix, Actors, MouseX, MouseY);

4. 방법 B: 렌더링 루프 통합 (효율적!)
   // 일반 렌더링 패스
   for (AActor* Actor : Actors) {
       RenderActorNormally(Actor); // 기존 렌더링
   }

   // 컬러피킹 패스 (같은 루프 재사용)
   SetColorPickingRenderState(DeviceContext);
   for (AActor* Actor : Actors) {
       RenderActorForColorPicking(DeviceContext, Actor); // 컬러피킹 렌더링
   }
   RestoreOriginalRenderState(DeviceContext);

   // 마우스 위치 읽기
   uint32_t UUID;
   if (ReadColorUUIDAt(DeviceContext, MouseX, MouseY, UUID)) {
       AActor* ClickedActor = GetActorByUUID(Actors, UUID);
   }

4. 종료 시
   DestroyColorPickResources();
*/

// Color Picking 전용 GPU 리소스 묶음
struct FColorPickResources
{
    ID3D11Texture2D* ColorIDTex = nullptr; // R32_UINT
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

    UINT Width = 0;
    UINT Height = 0;
};

// 전역 인스턴스 (엔진 초기화 시 생성/해제)
extern FColorPickResources GColorPick;

// ===== API =====

// 리소스 생성/삭제/리사이즈
void CreateColorPickResources(ID3D11Device* Device, UINT Width, UINT Height);
void ResizeColorPickResources(ID3D11Device* Device, UINT Width, UINT Height);
void DestroyColorPickResources();

// 컬러 피킹 패스 렌더링 (기존)
void RenderColorIDPass(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors);

// 개별 Actor의 컬러피킹 렌더링 (렌더링 루프에서 호출용)
void RenderActorForColorPicking(ID3D11DeviceContext* DC, AActor* Actor);

// 컬러피킹 렌더 상태 설정/해제
void SetColorPickingRenderState(ID3D11DeviceContext* DC);
void RestoreOriginalRenderState(ID3D11DeviceContext* DC);

// 특정 픽셀의 UUID 읽기
bool ReadColorUUIDAt(ID3D11DeviceContext* DC, int X, int Y, uint32_t& OutUUID);

// ===== 유틸리티 함수 =====

// UUID를 통해 Actor 찾기
AActor* GetActorByUUID(const TArray<AActor*>& Actors, uint32_t UUID);

// 마우스 위치에서 컬러피킹 수행
AActor* PerformColorPicking(ID3D11DeviceContext* DC,
    ID3D11DepthStencilView* DSV,
    const FMatrix& View,
    const FMatrix& Proj,
    const TArray<AActor*>& Actors,
    int MouseX,
    int MouseY);
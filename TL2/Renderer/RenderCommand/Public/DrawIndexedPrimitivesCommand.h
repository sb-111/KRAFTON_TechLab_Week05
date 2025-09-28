#pragma once
#include "RenderCommand.h"

#include "SetRenderTargetCommand.h"

// Forward declarations
class UMaterial;

/**
 * @brief 메시 렌더링 Command를 정의한 함수
 * Material 정보를 포함하여 정렬 가능
 */
class FRHIDrawIndexedPrimitivesCommand :
    public IRHICommand
{
public:
    FRHIDrawIndexedPrimitivesCommand(URHIDevice* InRHIDevice, UPrimitiveComponent* InComponent,
                                     const FMatrix& InViewMatrix, const FMatrix& InProjMatrix)
        : RHIDevice(InRHIDevice), Component(InComponent), ViewMatrix(InViewMatrix),
          ProjMatrix(InProjMatrix), MaterialID(0), MaterialPtr(nullptr),
          OverrideColor(FVector(1.0f, 1.0f, 1.0f)), bUseOverrideColor(false), bIsHovering(false)
    {
        // Material 정보 추출 (정렬을 위함)
        if (Component)
        {
            MaterialPtr = Component->GetMaterial();
            MaterialID = MaterialPtr ? reinterpret_cast<uintptr_t>(MaterialPtr) : 0;
        }
    }

    // 기즈모용 색상 오버라이드 생성자
    FRHIDrawIndexedPrimitivesCommand(URHIDevice* InRHIDevice, UPrimitiveComponent* InComponent,
                                     const FMatrix& InViewMatrix, const FMatrix& InProjMatrix,
                                     const FVector& InOverrideColor)
        : RHIDevice(InRHIDevice), Component(InComponent), ViewMatrix(InViewMatrix),
          ProjMatrix(InProjMatrix), MaterialID(0), MaterialPtr(nullptr),
          OverrideColor(InOverrideColor), bUseOverrideColor(true), bIsHovering(false)
    {
        // Material 정보 추출 (정렬을 위함)
        if (Component)
        {
            MaterialPtr = Component->GetMaterial();
            MaterialID = MaterialPtr ? reinterpret_cast<uintptr_t>(MaterialPtr) : 0;
        }
    }

    // 기즈모 호버링용 생성자
    FRHIDrawIndexedPrimitivesCommand(URHIDevice* InRHIDevice, UPrimitiveComponent* InComponent,
                                     const FMatrix& InViewMatrix, const FMatrix& InProjMatrix,
                                     const FVector& InOverrideColor, bool bInIsHovering)
        : RHIDevice(InRHIDevice), Component(InComponent), ViewMatrix(InViewMatrix),
          ProjMatrix(InProjMatrix), MaterialID(0), MaterialPtr(nullptr),
          OverrideColor(InOverrideColor), bUseOverrideColor(true), bIsHovering(bInIsHovering)
    {
        // Material 정보 추출 (정렬을 위함)
        if (Component)
        {
            MaterialPtr = Component->GetMaterial();
            MaterialID = MaterialPtr ? reinterpret_cast<uintptr_t>(MaterialPtr) : 0;
        }
    }

    void Execute() override;

    void SetupShaderForComponent(UPrimitiveComponent* InComponent);
    void RenderComponent(UPrimitiveComponent* InComponent);
    void RenderStaticMeshComponent(class UStaticMeshComponent* StaticMeshComp);
    void RenderGizmoComponent(class UStaticMeshComponent* StaticMeshComp);

    ERHICommandType GetCommandType() const override
    {
        return ERHICommandType::DrawIndexedPrimitives;
    }

    // Material 기반 정렬을 위한 접근자들
    uintptr_t GetMaterialID() const { return MaterialID; }
    class UMaterial* GetMaterial() const { return MaterialPtr; }
    UPrimitiveComponent* GetComponent() const { return Component; }

    // 정렬을 위한 비교 연산자
    bool operator<(const FRHIDrawIndexedPrimitivesCommand& Other) const
    {
        return MaterialID < Other.MaterialID;
    }

private:
    URHIDevice* RHIDevice;
    UPrimitiveComponent* Component;
    FMatrix ViewMatrix;
    FMatrix ProjMatrix;

    // Material 정렬을 위한 정보
    uintptr_t MaterialID;          // Material 포인터를 정수로 변환한 ID (정렬용)
    class UMaterial* MaterialPtr;  // 실제 Material 포인터

    // 기즈모 색상 오버라이드 (기즈모 전용)
    FVector OverrideColor;         // RGB 색상 (기즈모용)
    bool bUseOverrideColor;        // 색상 오버라이드 사용 여부
    bool bIsHovering;              // 호버링 상태 (노란색 하이라이트용)
};

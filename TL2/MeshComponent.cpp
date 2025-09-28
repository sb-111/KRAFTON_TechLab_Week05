#include "pch.h"
#include "MeshComponent.h"
#include "StaticMesh.h"
#include "ObjManager.h"

UMeshComponent::UMeshComponent()
    
{
}

UMeshComponent::~UMeshComponent()
{
    Material = nullptr;
}

void UMeshComponent::Render(URHIDevice* RHI, const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix)
{
    // MeshComponent는 기본적으로 StaticMeshComponent의 렌더링 방식과 유사하지만
    // 더 간단한 구조를 가질 수 있음
    // 현재는 기본 Material만 사용하는 간단한 구현

    if (!RHI)
    {
        return;
    }

    // Material이 설정되어 있지 않으면 기본 Material 사용
    UMaterial* ComponentMaterial = GetMaterial();
    if (!ComponentMaterial)
    {
        SetMaterial("StaticMeshShader.hlsl", EVertexLayoutType::PositionColorTexturNormal);
        ComponentMaterial = GetMaterial();
    }

    if (!ComponentMaterial)
    {
        return;
    }

    // Shader 및 Texture 바인딩은 DrawIndexedPrimitivesCommand에서 처리
    // Material별 정렬로 인한 Context Switching 최소화

    // 상수 버퍼 업데이트
    RHI->UpdateConstantBuffers(GetWorldMatrix(), ViewMatrix, ProjectionMatrix);

    // TODO: MeshComponent가 가진 특별한 메시 데이터가 있다면 여기서 렌더링
    // 현재는 하위 클래스에서 구체적인 구현을 해야 함
}

//void UMeshComponent::SetMeshResource(const FString& FilePath)
//{
//	MeshResource = FObjManager::LoadObjStaticMesh(FilePath);
//}
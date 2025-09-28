#include"pch.h"
#include "OBoundingBoxComponent.h"
#include "Vector.h"

std::vector<FVector> MakeVerticesFromFBox(const FBox& Box)
{
    const FVector& Min = Box.Min;
    const FVector& Max = Box.Max;

    return {
        {Min.X, Min.Y, Min.Z},
        {Max.X, Min.Y, Min.Z},
        {Min.X, Max.Y, Min.Z},
        {Max.X, Max.Y, Min.Z},
        {Min.X, Min.Y, Max.Z},
        {Max.X, Min.Y, Max.Z},
        {Min.X, Max.Y, Max.Z},
        {Max.X, Max.Y, Max.Z}
    };
}
UOBoundingBoxComponent::UOBoundingBoxComponent()
    : LocalMin(FVector{}), LocalMax(FVector{})
{
    SetMaterial("CollisionDebug.hlsl", EVertexLayoutType::PositionCollisionDebug);
}

void UOBoundingBoxComponent::SetFromVertices(const std::vector<FVector>& Verts)
{
    if (Verts.empty()) return;

    LocalMin = LocalMax = Verts[0];
    for (auto& v : Verts)
    {
        LocalMin = LocalMin.ComponentMin(v);
        LocalMax = LocalMax.ComponentMax(v);
    }
    FString MeshName = FString("OBB_") + AttachParent->GetName();
    UResourceManager::GetInstance().CreateBoxWireframeMesh(LocalMin, LocalMax, MeshName);
    //SetMeshResource(MeshName);
}

FBox UOBoundingBoxComponent::GetWorldBox() const
{
    auto corners = GetLocalCorners();

    FVector MinW = GetWorldTransform().TransformPosition(corners[0]);
    FVector MaxW = MinW;

    for (auto& c : corners)
    {
        FVector wc = GetWorldTransform().TransformPosition(c);
        MinW = MinW.ComponentMin(wc);
        MaxW = MaxW.ComponentMax(wc);
    }//MinW, MaxW
    return FBox();
}

FVector UOBoundingBoxComponent::GetExtent() const
{
    return (LocalMax - LocalMin) * 0.5f;
}

std::vector<FVector> UOBoundingBoxComponent::GetLocalCorners() const
{
    return {
        {LocalMin.X, LocalMin.Y, LocalMin.Z},
        {LocalMax.X, LocalMin.Y, LocalMin.Z},
        {LocalMin.X, LocalMax.Y, LocalMin.Z},
        {LocalMax.X, LocalMax.Y, LocalMin.Z},
        {LocalMin.X, LocalMin.Y, LocalMax.Z},
        {LocalMax.X, LocalMin.Y, LocalMax.Z},
        {LocalMin.X, LocalMax.Y, LocalMax.Z},
        {LocalMax.X, LocalMax.Y, LocalMax.Z}
    };
}


FBox UOBoundingBoxComponent::GetWorldOBBFromAttachParent() const
{
	
    if (!AttachParent) return FBox();

    // AttachParent의 로컬 코너들
    auto corners = GetLocalCorners();

    // 월드 변환된 첫 번째 점으로 초기화
    FVector MinW = AttachParent->GetWorldTransform().TransformPosition(corners[0]);
    FVector MaxW = MinW;

    for (auto& c : corners)
    {
        FVector wc = AttachParent->GetWorldTransform().TransformPosition(c);
        MinW = MinW.ComponentMin(wc);
        MaxW = MaxW.ComponentMax(wc);
    }
    //BBWorldMatrix
    return FBox(MinW, MaxW);
}

void UOBoundingBoxComponent::Render(URHIDevice* RHI, const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix)
{
    // 이 메서드는 더 이상 사용하지 않음 - 새로운 render command 체제에서는 DebugPass에서 처리
    // 호환성을 위해 유지하되 아무것도 하지 않음
}

void UOBoundingBoxComponent::GetBoundingBoxLines(TArray<FVector>& OutStart, TArray<FVector>& OutEnd, TArray<FVector4>& OutColor)
{
    // OBB 바운드 계산
    FBox WorldBox = GetWorldOBBFromAttachParent();
    if (!AttachParent) return;
    
    // 8개 꼭지점 정의
    const FVector& Min = WorldBox.Min;
    const FVector& Max = WorldBox.Max;
    
    const FVector v0(Min.X, Min.Y, Min.Z);
    const FVector v1(Max.X, Min.Y, Min.Z);
    const FVector v2(Max.X, Max.Y, Min.Z);
    const FVector v3(Min.X, Max.Y, Min.Z);
    const FVector v4(Min.X, Min.Y, Max.Z);
    const FVector v5(Max.X, Min.Y, Max.Z);
    const FVector v6(Max.X, Max.Y, Max.Z);
    const FVector v7(Min.X, Max.Y, Max.Z);
    
    // 선 색상 (노란색 OBB)
    FVector4 LineColor(1.0f, 1.0f, 0.0f, 1.0f);
    
    // --- 아래쪽 면 ---
    OutStart.Add(v0); OutEnd.Add(v1); OutColor.Add(LineColor);
    OutStart.Add(v1); OutEnd.Add(v2); OutColor.Add(LineColor);
    OutStart.Add(v2); OutEnd.Add(v3); OutColor.Add(LineColor);
    OutStart.Add(v3); OutEnd.Add(v0); OutColor.Add(LineColor);
    
    // --- 위쪽 면 ---
    OutStart.Add(v4); OutEnd.Add(v5); OutColor.Add(LineColor);
    OutStart.Add(v5); OutEnd.Add(v6); OutColor.Add(LineColor);
    OutStart.Add(v6); OutEnd.Add(v7); OutColor.Add(LineColor);
    OutStart.Add(v7); OutEnd.Add(v4); OutColor.Add(LineColor);
    
    // --- 옆면 기둥 ---
    OutStart.Add(v0); OutEnd.Add(v4); OutColor.Add(LineColor);
    OutStart.Add(v1); OutEnd.Add(v5); OutColor.Add(LineColor);
    OutStart.Add(v2); OutEnd.Add(v6); OutColor.Add(LineColor);
    OutStart.Add(v3); OutEnd.Add(v7); OutColor.Add(LineColor);
}

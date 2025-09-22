#pragma once
#include "ResourceBase.h"
#include "Enums.h"
#include <d3d11.h>
#include "Mesh.h"

class UMeshPNCT : public UMesh
{
public:
    DECLARE_CLASS(UMeshPNCT, UMesh)

    UMeshPNCT() = default;
    virtual ~UMeshPNCT() override;

    virtual void Load(const FString& InFilePath, ID3D11Device* InDevice) override;
    virtual void Load(FMeshData* InData, ID3D11Device* InDevice) override;

private:
    virtual void CreateVertexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice) override;
    virtual void CreateIndexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice) override;

    EVertexLayoutType VertexType = EVertexLayoutType::PositionColor;  // 버텍스 타입
};

#pragma once
#include "ResourceBase.h"
#include "Enums.h"
#include <d3d11.h>

class UMeshBillboard : public UMesh
{
public:
    DECLARE_CLASS(UMeshBillboard, UMesh)

    UMeshBillboard() = default;
    virtual ~UMeshBillboard() override;

    virtual void Load(const FString& InFilePath, ID3D11Device* InDevice);
    virtual void Load(FMeshData* InData, ID3D11Device* InDevice);

protected:
    virtual void CreateVertexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice);
    virtual void CreateIndexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice);

    ID3D11Buffer* VertexBuffer = nullptr;

    EVertexLayoutType VertexType = EVertexLayoutType::PositionColor;  // 버텍스 타입

};
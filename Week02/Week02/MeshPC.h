#pragma once
#include "ResourceBase.h"
#include "Enums.h"
#include <d3d11.h>
#include "Mesh.h"

class UMeshPC : public UMesh
{
public:
    DECLARE_CLASS(UMeshPC, UMesh)

    UMeshPC() = default;
    virtual ~UMeshPC() override;

    virtual void Load(const FString& InFilePath, ID3D11Device* InDevice) override;
    virtual void Load(FMeshData* InData, ID3D11Device* InDevice) override;

    ID3D11Buffer* GetVertexBuffer() const { return VertexBuffer; }
    ID3D11Buffer* GetIndexBuffer() const { return IndexBuffer; }
    uint32 GetVertexCount() { return VertexCount; }
    uint32 GetIndexCount() { return IndexCount; }
    void SetIndexCount(uint32 Cnt) { IndexCount = Cnt; }

    const FMeshData* GetMeshData() const { return MeshDataCPU; }

private:
    virtual void CreateVertexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice) override;
    virtual void CreateIndexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice) override;

    EVertexLayoutType VertexType = EVertexLayoutType::PositionColor;  // 버텍스 타입
};

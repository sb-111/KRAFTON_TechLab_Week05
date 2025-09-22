#pragma once
#include "PrimitiveComponent.h"
#include "MeshPNCT.h"

class TestMaterial;

class UMeshComponent : public UPrimitiveComponent
{
public:
    DECLARE_CLASS(UMeshComponent, UPrimitiveComponent)
    UMeshComponent();

protected:
    ~UMeshComponent() override;

public:
    template<typename T>
    void SetMeshResource(const FString& FilePath)
    {
        if (UResourceManager::GetInstance().Get<T>(FilePath))
        {
            MeshResource = UResourceManager::GetInstance().Get<T>(FilePath);
        }
        else
        {
            MeshResource = UResourceManager::GetInstance().Load<T>(FilePath);
        }
    }

    virtual UMesh* GetMeshResource() const { return MeshResource; }


protected:

    // 정점 데이터
    //FVertexSimple* Vertices;  // 정점 배열 주소
    //int VertexCount;          // 정점 개수

    UMesh* MeshResource = nullptr;
};
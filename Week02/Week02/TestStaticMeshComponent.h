#pragma once

#include "MeshComponent.h"
#include "Enums.h"
#include "StaticMesh.h"

class UStaticMesh;
class UMesh;
class UShader;
class UTexture;

class TestStaticMeshComponent : public UMeshComponent
{
public:
    DECLARE_CLASS(TestStaticMeshComponent, UMeshComponent)
    TestStaticMeshComponent();

protected:
    ~TestStaticMeshComponent() override;

public:
    void Render(URenderer* Renderer, const FMatrix& View, const FMatrix& Proj) override;

private:
    UStaticMesh* SMesh = nullptr;
};


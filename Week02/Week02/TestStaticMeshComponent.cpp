#include "pch.h"
#include "TestStaticMeshComponent.h"
#include "Mesh.h"
#include "Shader.h"
#include "Texture.h"
#include "ResourceManager.h"

TestStaticMeshComponent::TestStaticMeshComponent()
{

}

TestStaticMeshComponent::~TestStaticMeshComponent()
{

}

void TestStaticMeshComponent::Render(URenderer* Renderer, const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix)
{
    Renderer->UpdateConstantBuffer(GetWorldMatrix(), ViewMatrix, ProjectionMatrix);
    Renderer->PrepareShader(GetMaterial()->GetShader());
    Renderer->DrawIndexedPrimitiveComponent(GetMeshResource(), D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}


#include "pch.h"
#include "GizmoArrowComponent.h"
#include "MeshPC.h"

UGizmoArrowComponent::UGizmoArrowComponent()
{
    SetMeshResource<UMeshPC>("Arrow.obj");
    SetMaterial("Primitive.hlsl");
}

UGizmoArrowComponent::~UGizmoArrowComponent()
{

}
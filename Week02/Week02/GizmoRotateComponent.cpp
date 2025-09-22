#include "pch.h"
#include "GizmoRotateComponent.h"
#include "MeshPC.h"

UGizmoRotateComponent::UGizmoRotateComponent()
{
    SetMeshResource<UMeshPC>("RotationHandle.obj");
    SetMaterial("Primitive.hlsl");
}

UGizmoRotateComponent::~UGizmoRotateComponent()
{
}

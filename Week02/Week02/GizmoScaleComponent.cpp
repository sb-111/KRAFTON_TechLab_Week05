#include "pch.h"
#include "GizmoScaleComponent.h"
#include "MeshPC.h"

UGizmoScaleComponent::UGizmoScaleComponent()
{
    SetMeshResource<UMeshPC>("ScaleHandle.obj");
    SetMaterial("Primitive.hlsl");
}

UGizmoScaleComponent::~UGizmoScaleComponent()
{
}

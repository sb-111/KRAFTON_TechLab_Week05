#pragma once
#include "PrimitiveComponent.h"

class UMeshComponent : public UPrimitiveComponent
{
public:
    DECLARE_CLASS(UMeshComponent, UPrimitiveComponent)
    UMeshComponent();

protected:
    ~UMeshComponent() override;

public:
    // Render override from PrimitiveComponent
    void Render(URHIDevice* RHI, const FMatrix& View, const FMatrix& Proj) override;

protected:

};
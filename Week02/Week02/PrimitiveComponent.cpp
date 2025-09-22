#include "pch.h"
#include "PrimitiveComponent.h"

void UPrimitiveComponent::SetMaterial(const FString& FilePath)
{
    //Material = UResourceManager::GetInstance().GetOrCreateMaterial(FilePath, layoutType);

    Material = UResourceManager::GetInstance().Load<UMaterial>(FilePath, UResourceManager::GetInstance().ShaderToInputLayoutMap[FilePath]);
}
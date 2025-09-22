#pragma once

class TestMaterial
{
public:
	const FString& GetVSName() { return VSName; }
	const FString& GetPSName() { return PSName; }
	const FString& GetSamplerName() { return SamplerName; }
	const FString& GetTextureName() { return TextureName; }
	const FVector4& GetColor() { return Color; }

private:
	const FString VSName;
	const FString PSName;
	const FString SamplerName;
	const FString TextureName;
	const FVector4 Color = { 1.0f, 1.0f, 1.0f, 1.0f };
};
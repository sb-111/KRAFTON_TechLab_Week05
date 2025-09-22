#include "pch.h"
#include "MeshBillboard.h"
#include "MeshLoader.h"
#include "ResourceManager.h"

UMeshBillboard::~UMeshBillboard()
{
}

void UMeshBillboard::Load(const FString& InFilePath, ID3D11Device* InDevice)
{
    assert(InDevice);

    MeshDataCPU = UMeshLoader::GetInstance().LoadMesh(InFilePath.c_str());
    //	FMeshData* Data = UMeshLoader::GetInstance().LoadMesh(InFilePath.c_str());
    CreateVertexBuffer(MeshDataCPU, InDevice);
    CreateIndexBuffer(MeshDataCPU, InDevice);

    VertexCount = MeshDataCPU->Vertices.size();
    IndexCount = MeshDataCPU->Indices.size();
}

void UMeshBillboard::Load(FMeshData* InData, ID3D11Device* InDevice)
{

    if (VertexBuffer)
    {
        VertexBuffer->Release();
    }
    if (IndexBuffer)
    {
        IndexBuffer->Release();
    }

    CreateVertexBuffer(InData, InDevice);
    CreateIndexBuffer(InData, InDevice);

    VertexCount = InData->Vertices.size();
    IndexCount = InData->Indices.size();
}

void UMeshBillboard::CreateVertexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice)
{
    D3D11_BUFFER_DESC vbd = {};
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vinitData = {};
    HRESULT hr;

    vbd.Usage = D3D11_USAGE_DYNAMIC;
    vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    std::vector<FBillboardVertexInfo_GPU> vertexArray;
    vertexArray.reserve(InMeshData->Vertices.size());//billboard world position
    for (size_t i = 0;i < InMeshData->Vertices.size();++i)
    {
        FBillboardVertexInfo_GPU VertexInfo;
        VertexInfo.Position[0] = InMeshData->Vertices[i].X;
        VertexInfo.Position[1] = InMeshData->Vertices[i].Y;
        VertexInfo.Position[2] = InMeshData->Vertices[i].Z;

        VertexInfo.CharSize[0] = InMeshData->UV[i].X;
        VertexInfo.CharSize[1] = InMeshData->UV[i].Y;

        VertexInfo.UVRect[0] = InMeshData->Color[i].X;
        VertexInfo.UVRect[1] = InMeshData->Color[i].Y;
        VertexInfo.UVRect[2] = InMeshData->Color[i].Z;
        VertexInfo.UVRect[3] = InMeshData->Color[i].W;
        vertexArray.push_back(VertexInfo);
    }
    vbd.ByteWidth = static_cast<UINT>(sizeof(FBillboardVertexInfo_GPU) * vertexArray.size());
    vinitData.pSysMem = vertexArray.data();

    hr = InDevice->CreateBuffer(&vbd, &vinitData, &VertexBuffer);

    assert(SUCCEEDED(hr));
}

void UMeshBillboard::CreateIndexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice)
{
    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.ByteWidth = static_cast<UINT>(sizeof(uint32) * InMeshData->Indices.size());
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    ibd.CPUAccessFlags = 0;

    D3D11_SUBRESOURCE_DATA iinitData = {};
    iinitData.pSysMem = InMeshData->Indices.data();

    HRESULT hr = InDevice->CreateBuffer(&ibd, &iinitData, &IndexBuffer);

    assert(SUCCEEDED(hr));
}
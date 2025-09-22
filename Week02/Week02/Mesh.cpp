#include "pch.h"
#include "MeshPNCT.h"
#include "MeshLoader.h"
#include "ResourceManager.h"

UMesh::~UMesh()
{
    ReleaseResources();
}

void UMesh::Load(const FString& InFilePath, ID3D11Device* InDevice)
{
    assert(InDevice);

    MeshDataCPU = UMeshLoader::GetInstance().LoadMesh(InFilePath.c_str());
    //	FMeshData* Data = UMeshLoader::GetInstance().LoadMesh(InFilePath.c_str());
    CreateVertexBuffer(MeshDataCPU, InDevice);
    CreateIndexBuffer(MeshDataCPU, InDevice);

    VertexCount = MeshDataCPU->Vertices.size();
    IndexCount = MeshDataCPU->Indices.size();
}

void UMesh::Load(FMeshData* InData, ID3D11Device* InDevice)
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

void UMesh::CreateVertexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice)
{
    D3D11_BUFFER_DESC vbd = {};
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vinitData = {};
    HRESULT hr;

    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.CPUAccessFlags = 0;
    // FMeshData의 Vertices + Color를 FVertexSimple로 조합
    std::vector<FVertexSimple> vertexArray;
    vertexArray.reserve(InMeshData->Vertices.size());

    for (size_t i = 0; i < InMeshData->Vertices.size(); ++i)
    {
        FVertexSimple vertex;
        vertex.Position = InMeshData->Vertices[i];
        vertex.Color = (i < InMeshData->Color.size()) ? InMeshData->Color[i] : FVector4(1, 1, 1, 1);
        vertexArray.push_back(vertex);
    }

    vbd.ByteWidth = static_cast<UINT>(sizeof(FVertexSimple) * vertexArray.size());
    vinitData.pSysMem = vertexArray.data();

    hr = InDevice->CreateBuffer(&vbd, &vinitData, &VertexBuffer);

    assert(SUCCEEDED(hr));
}

void UMesh::CreateIndexBuffer(FMeshData* InMeshData, ID3D11Device* InDevice)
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

void UMesh::ReleaseResources()
{
    if (VertexBuffer)
    {
        VertexBuffer->Release();
    }
    if (IndexBuffer)
    {
        IndexBuffer->Release();
    }
}

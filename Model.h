#ifndef __MODEL_H__
#define __MODEL_H__

#include <DirectXMath.h>
#include <vector>
#include <cmath>
#include <algorithm>
#include <memory>
#include <functional>
#include <unordered_map>
#include "Shader.h"
#include "MeshBuffer.h"
#include "Texture.h"

#include "assimp/Importer.hpp"
#include "assimp/cimport.h"
#include "assimp/scene.h"
#include "assimp/matrix4x4.h"

#include "DirectXTex/SimpleMath.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;

class Model
{

public:
	struct Vertex
	{
		DirectX::XMFLOAT3 pos;
		DirectX::XMFLOAT3 normal;
		DirectX::XMFLOAT2 uv;
		int		boneIndex[4];
		float	boneWeight[4];
		int		boneCount = 0;
	};
	struct Material
	{
		DirectX::XMFLOAT4 diffuse;
		DirectX::XMFLOAT4 ambient;
		DirectX::XMFLOAT4 specular;
		std::shared_ptr<Texture> texture;
	};
	using Materials = std::vector<Material>;
	struct Mesh
	{
		std::shared_ptr<MeshBuffer> mesh;
		unsigned int materialID;
	};
	using Meshes = std::vector<Mesh>;

	struct RemakeInfo
	{
		UINT vtxNum;
		void* dest;
		const void* source;
		UINT idxNum;
		const void* idx;
	};

	// ウェイト情報　20231225 追加
	struct WEIGHT {
		std::string bonename;						// ボーン名
		std::string meshname;						// メッシュ名
		float weight;								// ウェイト値
		int	vertexindex;							// 頂点インデックス
	};

	//ボーン構造体
	struct BONE
	{
		std::string Bonename;						// ボーン名
		std::string Meshname;						// メッシュ名
		std::string Armaturename;					// アーマチュア名
		SimpleMath::Matrix Matrix;
		SimpleMath::Matrix AnimationMatrix;
		SimpleMath::Matrix OffsetMatrix;
		int			idx;
		std::vector<WEIGHT> weights;				// このボーンが影響を与える頂点インデックス・ウェイト値
	};

	struct CBBoneCombMatrix {
		XMFLOAT4X4 BoneCombMtx[400];						// ボーンコンビネーション行列
	};
public:
	Model();
	~Model();
	void SetVertexShader(Shader* vs);
	void SetPixelShader(Shader* ps);
	const Mesh* GetMesh(unsigned int index) const;
	unsigned int GetMeshNum() const;

public:
	bool Load(const char* file, float scaleBase = 1.0f, bool flip = false, bool simple = false);
	void LoadAnimation(const char* FileName, const char* Name, bool flip);
	void Draw(int texSlot = 0);
	static bool s_depthOnly;     // true の間は深度だけ描く(影の深度マップ用。ピクセルシェーダーを外す)
	static int  s_drawCalls;     // Draw の回数(調整パネルの表示用。毎フレーム 0 に戻す)
	// 読み込んだ頂点を囲む球(ScaleBase をかける前の座標)。画面の外のものを描かない(カリング)のに使う
	bool GetBounds(DirectX::XMFLOAT3& center, float& radius) const
	{
		if (m_bbMin.x > m_bbMax.x) return false;
		center = { (m_bbMin.x + m_bbMax.x) * 0.5f, (m_bbMin.y + m_bbMax.y) * 0.5f, (m_bbMin.z + m_bbMax.z) * 0.5f };
		const float dx = m_bbMax.x - m_bbMin.x, dy = m_bbMax.y - m_bbMin.y, dz = m_bbMax.z - m_bbMin.z;
		radius = 0.5f * sqrtf(dx * dx + dy * dy + dz * dz);
		return true;
	}
	DirectX::XMFLOAT3 m_bbMin = { 1e30f, 1e30f, 1e30f }, m_bbMax = { -1e30f, -1e30f, -1e30f };
	// ボーンの名前と、シェーダーに渡る番号(BONEINDEX)の一覧。脚のボーンだけ動かす、などに使う
	template <class F> void ForEachBone(F f) const { for (const auto& b : m_Bone) f(b.first, (int)b.second.idx); }
	
	void UpdateAnimation(const char* AnimationName, int Frame);
	void UpdateBoneMatrix(const aiNode* node, const Matrix& matrix);

	void RemakeVertex(int vtxSize, const std::function<void(RemakeInfo& data)>& func);
	void CreateBone(const aiNode* node);
	void BoneUpdate();
	SimpleMath::Matrix GetScaleBaseMatrix();
	float GetScaleBase();
private:
	void MakeDefaultShader();
	bool CreateConstantBufferWrite(
		ID3D11Device* device,					// デバイスオブジェクト
		unsigned int bytesize,					// コンスタントバッファサイズ
		ID3D11Buffer** pConstantBuffer			// コンスタントバッファ
	);
	std::vector<BONE> GetBoneInfo(const aiMesh* mesh);
	DirectX::SimpleMath::Matrix aiMtxToDxMtx(const aiMatrix4x4& aimatrix);

private:
	Assimp::Importer* importer = nullptr;					// assimpの設定
	const aiScene* m_pScene = nullptr;						// ロード済みモデル情報
	static std::shared_ptr<VertexShader> m_defVS;			// 頂点シェーダー
	static std::shared_ptr<PixelShader> m_defPS;			// ピクセルシェーダー
	std::vector<Matrix> m_bonecombmtxcontainer;				// ボーンコンビネーション行列の配列

	std::unordered_map<std::string, BONE> m_Bone;			// ボーンデータ（名前で参照）
	ID3D11Buffer* m_BoneCombMtxCBuffer = nullptr;						// 定数バッファ
	std::unordered_map<std::string, const aiScene*> m_Animation;

private:
	Meshes m_meshes;
	Materials m_materials;
	VertexShader* m_pVS;
	PixelShader* m_pPS;
	float m_scaleBase = 1.0f;		// モデルのスケール倍率 座標変換時に扱うのでmodelクラス内では現状扱わない
	char* filepath;
};


#endif // __MODEL_H__
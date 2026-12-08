#pragma once

// ============================================================================
// DreadPostProcessSetup.h
// DreadPostProcess.hlsl の DreadCB(register b0) と一致させるC++側構造体
// ============================================================================
struct DreadCBData
{
	float dreadFactor;   // EnemyAI::GetPlayerDreadFactor() をそのまま渡す
	float time;          // アプリ起動からの累積秒数(毎フレーム加算)
	float heartbeatBPM;  // 平常時60程度 -> Chase中に140~160まで補間して上げる
	float _pad0;
};

// ----------------------------------------------------------------------------
// 導入手順:
//
// 1. シーンをオフスクリーンのRenderTargetTexture(g_SceneColor)に描画する
//    (既存のバックバッファ直描きから、一度テクスチャ経由に変更する必要がある)。
//
// 2. フルスクリーン三角形を1枚、頂点バッファなしで DrawInstanced(3, 1, 0, 0)
//    のように描画するだけでVSMain側がUVを生成してくれる。
//
// 3. 毎フレームの更新例:
//
//      float targetBPM = 60.0f;
//      if (enemyAI.IsChasing())
//      {
//          // dreadFactorが高いほど心拍を上げる(距離が近いほど速く)
//          targetBPM = lerp(90.0f, 160.0f, dreadFactor);
//      }
//      // 急に切り替わると不自然なので毎フレーム補間する
//      currentBPM = lerp(currentBPM, targetBPM, deltaTime * 2.0f);
//
//      dreadCB.dreadFactor  = enemyAI.GetPlayerDreadFactor(playerPos);
//      dreadCB.time        += deltaTime;
//      dreadCB.heartbeatBPM = currentBPM;
//
// 4. 効果音との連動もおすすめ: dreadFactorが0.5を超えたタイミングで
//    心拍SEをフェードインさせると、視覚+聴覚の相乗効果で恐怖感が跳ね上がる。
// ----------------------------------------------------------------------------

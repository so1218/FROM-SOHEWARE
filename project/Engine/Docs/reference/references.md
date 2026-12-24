# 参考文献

描画の技術を実装するときに参考にした講演・論文・記事です。技術ごとに、参考にしたものと、それを使っているコードを並べています。

## PBR

金属度とラフネスによる Cook-Torrance のスペキュラ。法線の分布は GGX、遮蔽は Smith (Schlick-GGX)、フレネルは Schlick の近似を使う。

- Brian Karis「Real Shading in Unreal Engine 4」(SIGGRAPH 2013 Course, Epic Games) [PDF](https://cdn2.unrealengine.com/Resources/files/2013SiggraphPresentationsNotes-26915738.pdf)
- Bruce Walter ほか「Microfacet Models for Refraction through Rough Surfaces」(EGSR 2007) [論文](https://www.cs.cornell.edu/~srm/publications/EGSR07-btdf.html)

コード: `Engine/Shaders/Common/PBRUtils.hlsli`

## ボリュメトリックフォグ

### フロクセルの構成

視錐台を 3D の箱に分け、箱ごとに霧の濃さと光を入れてから、手前から奥へ積み上げる。

- Bartlomiej Wronski「Volumetric Fog: Unified Compute Shader Based Solution to Atmospheric Scattering」(SIGGRAPH 2014, Ubisoft Montreal) [PDF](https://www.advances.realtimerendering.com/s2014/wronski/bwronski_volumetric_fog_siggraph2014.pdf)
- Fabian Bauer「Creating the Atmospheric World of Red Dead Redemption 2: A Complete and Integrated Solution」(SIGGRAPH 2019, Rockstar) [講演の一覧](https://advances.realtimerendering.com/s2019/)
- 解説記事「Froxelを用いたボリューメトリックフォグの実装」(Zenn) [記事](https://zenn.dev/inpro/articles/73bc866b0d5d15)

コード: `Engine/Shaders/Volumetric/VolumetricFogInjection.CS.hlsl`、`Engine/Shaders/Volumetric/VoxelIntegrate.CS.hlsl`

### 積み上げの式

箱の中で光が減っていく分も含めて積分する。

- Sébastien Hillaire「Physically Based and Unified Volumetric Rendering in Frostbite」(SIGGRAPH 2015, Electronic Arts) [講演の一覧](https://advances.realtimerendering.com/s2015/index.html)

コード: `Engine/Shaders/Volumetric/VoxelIntegrate.CS.hlsl`

### 調べる位置を毎フレームずらす

Interleaved Gradient Noise で、箱の中で調べる位置をピクセルとフレームごとにずらし、時間方向に平均する。

- Jorge Jimenez「Next Generation Post Processing in Call of Duty: Advanced Warfare」(SIGGRAPH 2014, Activision) [ページ](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/)
- Alan Wolfe「Interleaved Gradient Noise: A Different Kind of Low Discrepancy Sequence」[記事](https://blog.demofox.org/2022/01/01/interleaved-gradient-noise-a-different-kind-of-low-discrepancy-sequence/)

コード: `Engine/Shaders/Volumetric/VolumetricFogInjection.CS.hlsl`

### 散乱の向き

前方に強く散る Henyey-Greenstein と、後方に散るものを混ぜる。

- Julian Fong ほか「Production Volume Rendering」(SIGGRAPH 2017 Course) [ACM](https://dl.acm.org/doi/10.1145/3084873.3084907)

コード: `Engine/Shaders/Volumetric/VolumetricFogInjection.CS.hlsl`

### 霧の形の 3D ノイズ

パーリンノイズで大きな形を作り、ウォーリーノイズで縁を削る。読む位置を別のノイズでゆがめて、形を崩す。

- Andrew Schneider「The Real-time Volumetric Cloudscapes of Horizon Zero Dawn」(SIGGRAPH 2015, Guerrilla Games) [講演の一覧](https://advances.realtimerendering.com/s2015/index.html)
- Steven Worley「A Cellular Texture Basis Function」(SIGGRAPH 1996) [ACM](https://dl.acm.org/doi/10.1145/237170.237267)
- Inigo Quilez「Domain Warping」[記事](https://iquilezles.org/articles/warp/)

コード: `Engine/Shaders/Volumetric/Generate3DNoise.CS.hlsl`、`Engine/Shaders/Volumetric/VolumetricFogInjection.CS.hlsl`

### 前のフレームと混ぜる

箱の中心が前のフレームでどこにあったかを奥行きも含めて求めて読み、周り 3×3×3 の平均とばらつきから外れた履歴は切り詰める。光が急に変わった所は、今のフレームを多めに混ぜる。

- Marco Salvi「An Excursion in Temporal Supersampling」(GDC 2016, NVIDIA) [PDF](https://developer.download.nvidia.com/gameworks/events/GDC2016/msalvi_temporal_supersampling.pdf)
- Brian Karis「High-Quality Temporal Supersampling」(SIGGRAPH 2014, Epic Games) [講演の一覧](https://advances.realtimerendering.com/s2014/index.html)
- Ke Xu「Temporal Antialiasing in Uncharted 4」(SIGGRAPH 2016, Naughty Dog) [講演の一覧](https://advances.realtimerendering.com/s2016/index.html)

コード: `Engine/Shaders/Volumetric/VoxelTemporalResolve.CS.hlsl`

### 隣の箱とならす

隣の 6 つの箱のうち、明るさと濃さが近いものほど強く混ぜる。明るさは BT.709 の重みで求める。

- ITU-R「Recommendation BT.709」[ページ](https://www.itu.int/rec/R-REC-BT.709)

コード: `Engine/Shaders/Volumetric/VoxelSpatialFilter.CS.hlsl`

## 草と植物

### 生成

格子に合わせて置き、マスの中で乱数でずらす。作り直しても同じ場所に同じ草が生える。

- Eric Wohllaib「Procedural Grass in 'Ghost of Tsushima'」(GDC 2021, Sucker Punch Productions) [GDC Vault](https://gdcvault.com/play/1027214)

コード: `Engine/Shaders/Environment/GrassGeneration.CS.hlsl`、`Engine/Shaders/Environment/FoliageGeneration.CS.hlsl`

### カリング

視錐台と距離で調べ、見えた数を Wave ごとにまとめてから書き込む場所を取り、ExecuteIndirect で描く。

- Ulrich Haar、Sebastian Aaltonen「GPU-Driven Rendering Pipelines」(SIGGRAPH 2015, Ubisoft) [PDF](https://advances.realtimerendering.com/s2015/aaltonenhaar_siggraph2015_combined_final_footer_220dpi.pdf)
- Microsoft「Wave Intrinsics」(DirectXShaderCompiler Wiki) [ページ](https://github.com/microsoft/directxshadercompiler/wiki/wave-intrinsics)

コード: `Engine/Shaders/Environment/GrassCulling.CS.hlsl`、`Engine/Shaders/Environment/FoliageCulling.CS.hlsl`

### しなりと見た目

3 次ベジェ曲線で草を曲げ、曲げても長さが変わらないようにする。葉の薄さは、光が裏から透ける量で出す。

- Eric Wohllaib「Procedural Grass in 'Ghost of Tsushima'」(GDC 2021, Sucker Punch Productions) [GDC Vault](https://gdcvault.com/play/1027214)
- Tiago Sousa「Vegetation Procedural Animation and Shading in Crysis」(GPU Gems 3, 第 16 章) [ページ](https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-16-vegetation-procedural-animation-and-shading-crysis)
- Gilbert Sanders「Between Tech and Art: The Vegetation of 'Horizon Zero Dawn'」(GDC 2018, Guerrilla Games) [GDC Vault](https://www.gdcvault.com/play/1025530)

コード: `Engine/Shaders/Environment/Grass.VS.hlsl`、`Engine/Shaders/Environment/Grass.PS.hlsl`、`Engine/Shaders/Environment/Foliage.PS.hlsl`、`Engine/Shaders/Environment/TreeFoliage.PS.hlsl`

### 体の跡

プレイヤーや敵の周りの草と霧を押しのける向きと強さを、プレイヤーを中心に動く地図に書く。地図が動いても前のフレームの跡をずらして読み、少しずつ薄くする。

- Eric Wohllaib「Procedural Grass in 'Ghost of Tsushima'」(GDC 2021, Sucker Punch Productions) [GDC Vault](https://gdcvault.com/play/1027214)

コード: `Engine/Shaders/Environment/WorldInteraction.CS.hlsl`

## 雷

板に描いた稲妻で、中心の芯と外側の光を分けて求め、乱数で明滅させる。

- Patricio Gonzalez Vivo、Jen Lowe「The Book of Shaders: Random」[ページ](https://thebookofshaders.com/10/)
- Inigo Quilez「Useful Little Functions」[記事](https://iquilezles.org/articles/functions/)

コード: `Engine/Shaders/Environment/Lightning.VS.hlsl`、`Engine/Shaders/Environment/Lightning.PS.hlsl`

## ブルーム

縮めるときは 13 か所を重みを付けて混ぜ、広げるときは 3×3 のテントフィルタで混ぜる。

- Jorge Jimenez「Next Generation Post Processing in Call of Duty: Advanced Warfare」(SIGGRAPH 2014, Activision) [ページ](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/)

コード: `Engine/Shaders/PostProcess/Downsample.PS.hlsl`、`Engine/Shaders/PostProcess/Upsample.PS.hlsl`

## 被写界深度

サンプルを黄金角ずつ回して円の中に並べ、ピクセルごとに回転をずらして縞を抑える。

- Jorge Jimenez「Next Generation Post Processing in Call of Duty: Advanced Warfare」(SIGGRAPH 2014, Activision) [ページ](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/)

コード: `Engine/Shaders/PostProcess/DoF.PS.hlsl`

## SSAO

法線の向きの半球の中でサンプルを取り、距離で弱めて、深度が大きく変わる所のにじみを抑える。

- Martin Mittring「Finding Next Gen: CryEngine 2」(SIGGRAPH 2007 Course, Crytek) [講演の一覧](https://www.advances.realtimerendering.com/s2007/index.html)
- John Chapman「SSAO Tutorial」[記事](http://john-chapman-graphics.blogspot.com/2013/01/ssao.html)

コード: `Engine/Shaders/PostProcess/SSAO.PS.hlsl`

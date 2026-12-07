# 技術文件：熱帶島嶼雲霄飛車 + 潟湖水面（P3 + P4）

> 學號：B11415023　　影片連結：＿＿＿＿（1~2 分鐘）
> 原始碼：`final/`（CMake）　執行檔：`final/build/Release/WaterSurface.exe`

[TOC]

---

## 0. 架構

```
main.cpp ─ 高 DPI、字型、命令列、--selftest、軟體 OpenGL 備援
TrainWindow ─ FLTK 面板（編輯器 / 遊戲兩組）、計時器、物理、遊戲步進
TrainView ─ 相機（World / Train / Top / 遊戲強制鏡頭）、選取與拖曳、HUD
   │  每一幀：組 FrameParams → Renderer::render()
   │  舊的 glBegin 繪圖（遊戲物件、遊戲軌道、乘客）→ legacyOpaque 回呼
Renderer ─ shader 式繪圖：地形、潟湖、天空、軌道、列車、景物、後製
CTrack / Layout ─ 曲線、弧長表、預設 8 字形與元素插槽（沿用我的 P3）
CGame ─ Save the Penguins 遊戲規則（沿用我的 P3）
shaders/ ─ common.glsl（天空、波浪、PBR 工具）+ 各 pass
tools/modelprep ─ glTF → .mesh（減面、縮放、1K 貼圖）
```

### 0.1 一幀的流程（`Renderer::render`）

| # | Pass | 說明 |
|---|---|---|
| 0 | 波動方程式 | `sim.frag`，1/120 s 固定步長，每幀 1~6 步 |
| 1 | 陰影 | 遠景 2048²、260 m（跟著相機看的地面點）；High 另有近景 2048²、70 m |
| 2 | 平面反射 | 相機對 y = 水面鏡射，clip plane 只留水面以上，1/2（Medium 1/3）解析度 |
| 3 | 主畫面 | RGBA16F HDR：天空 → 地形 → 景物 → 軌道 → 列車 → legacy 物件 |
| 4 | 折射複本 | blit 主畫面顏色 + 深度 |
| 4b | SSAO | 半解析度，模糊後乘回主畫面（High） |
| 5 | 水面 | 讀 2、4；之後畫半透明的煙等 |
| 6 | Bloom | 亮部 → 6 層降 / 升採樣 |
| 7 | God rays | 往太陽螢幕位置的 48 步徑向取樣（High） |
| 8 | 後製 | ACES、調色、FXAA、暗角 → 視窗；再畫 HUD |

---

## 1. 曲線與列車（P3）

### 1.1 曲線
每段取 `P[i-1..i+2]`，`t ∈ [0,1)`，索引 mod n，所以永遠封閉。

| 種類 | 權重 / 性質 |
|---|---|
| Linear | `(1−t)P[i] + tP[i+1]` |
| Cardinal | tension s = 0.5：`w0 = −s t³+2s t²−s t`，… C1，通過控制點 |
| B-Spline | `(1−t)³/6, (3t³−6t²+4)/6, (−3t³+3t²+3t+1)/6, t³/6`，C2 |
| Interpolating C2 | 解 `Q[i−1]+4Q[i]+Q[i+1] = 6P[i]`（Gauss-Seidel），用 Q 當 B-spline 控制多邊形 |

### 1.2 座標系
```
forward = normalize(P(u+e) − P(u−e))
right   = normalize(forward × orient(u))     // orient 用同一組權重內插
up      = right × forward
```
用內插的 orient 取代世界 Y 軸，loop 頂端 forward 與 Y 平行時也不會翻。
`--selftest`：全軌道最大 |dot| = 0.0000，相鄰 0.5 單位的 up 夾角餘弦最小 0.942。

### 1.3 弧長參數化
每段 64 個樣本累加線段長度得 `u → s` 表；`s → u` 用二分搜尋 + 線性內插。
控制點一變就重建。等弧長每步距離的變異係數 0.8%（依參數移動 45.8%）。

### 1.4 列車與輪架
每節車中心在 `s − i·CAR_SPACING`；前後輪架在 `±1.05·TRAIN_SCALE`，各自取該點的
座標系（過彎時相對車身轉動）；車身位置 = 兩輪架中點，方向 = 後輪架指向前輪架，
所以車身兩端都在軌道上。

### 1.5 物理
`v = sqrt(2(E − g·y))`，第一個坡由鏈條以滑桿速度等速拉上，越過坡頂後自由落下，
每步扣摩擦。`--selftest`：高度與速度相關係數 −0.72，速度 1.00 ~ 2.34。

### 1.6 其他
Adaptive（轉角 > 2°、離弦 > 0.04 時遞迴細分，最多 7 層：1842 段 vs 8128）、
Insert Loop、Sketch（筆跡平滑 → 弧長等距取點 → Interpolating C2）、
Branch / Switch、支柱（交叉處不穿過下方軌道）。隧道、冒煙、櫻花拱門依使用者要求移除。

### 1.7 非平坦地形
```
hills(x,z) = 28 · max(0, fbm − 0.28) · smooth(12, 70, 離岸距離)
height     = basin + min(hills, min_k [ (y_k − 3) + 0.5 · max(0, d_k − 14) ] − basin)
```
`y_k`、`d_k` 是軌道取樣點（每 5 單位）的高度與水平距離，用 60×60 格子加速。
地形改變時重建地面網格、景物與支柱；拖曳控制點時等停 0.4 秒才重建。

---

## 2. 水面生成（P4）

三種方式共用同一個水面網格（384² 頂點、±115 單位），`uWaveMode` 決定高度來源。

### 2.1 Sine waves（Gerstner，GPU Gems ch.1）
```
θ_i = k_i (D_i · xz) − ω_i t,   k = 2π/L,   ω = sqrt(g k)（深水色散）
位移 = Σ ( Q_i A_i D_i.x cosθ, A_i sinθ, Q_i A_i D_i.y cosθ ),   Q_i = 0.55 / (k_i A_i N)
法線 = ( −Σ D.x k A cosθ,  1 − Σ Q k A sinθ,  −Σ D.y k A cosθ )
```
8 組波（波長 0.8 ~ 9 m），再加 10 組只影響法線的細漣漪。`waves` 滑桿乘上所有振幅。

### 2.2 Height maps（GPU Gems 2 ch.18）
200 張 512² 動畫高度圖縮成 256²，存成 `GL_TEXTURE_2D_ARRAY`。
```
layer(uv, f) = mix(tex(uv, floor f), tex(uv, floor f + 1), fract f) − 0.5
H = 0.55 · layer(xz/22 + (0.008t, 0), 12t) + 0.22 · layer(R·xz/8 + (0, 0.015t), 9t + 77)
```
即 `H = Σ b(A x + B, A z + B, A t + B)`，兩層不同縮放、方向、速度與起始畫格；
vertex shader 讀貼圖位移，法線用中央差分。

### 2.3 Wave equation
```
y(t+1) = (2 − d) y(t) − (1 − d) y(t−1) + k · (y_E + y_W + y_N + y_S − 4y),   k = (c Δt / Δx)²
```
256² RG32F 兩張貼圖 ping-pong（R = 現在、G = 上一步），c = 7、Δt = 1/120 s、
Δx ≈ 0.9，阻尼 d = 0.004。池岸遮罩讓陸地格子固定為 0。
擾動是高斯凸起，**同時加到現在與上一步**（只有位移沒有初速；只加一邊的話
Verlet 會把它當成速度，一直往同方向跑——這是實測抓到的 bug）。
來源：Shift + 點水面、列車離水面 < 4.5 時每幀一個、每 0.35 秒一滴雨。

---

## 3. 水面渲染（P4）

### 3.1 Sky mapping（Scene Refl 關）
反射 `R = reflect(−V, N)` 查 HDRI；折射 `refract(−V, N, 1/1.33)` 打到水面下 3 單位的
假想地板，取沙子貼圖，乘上穿過水的陽光；不使用任何額外 pass。

### 3.2 Multi-pass 場景反射折射（Scene Refl 開）
- 反射：view 乘上對水面的鏡射矩陣，`gl_ClipDistance` 只留 y > 水面，畫進半解析度 FBO。
- 折射：主畫面顏色 + 深度的複本；取樣座標依法線 xz 偏移，若偏移後的點在水面以上
  就退回不偏移。用深度重建水下點，算水中路徑長 → Beer–Lambert 吸收
  `T = exp(−(0.40, 0.075, 0.06) · d)`（紅光先被吃掉，淺處青綠）。
- `F = 0.02 + 0.98 (1 − N·V)⁵`，`顏色 = mix(折射, 反射, F) + GGX 太陽高光`，岸邊淺處加泡沫。

### 3.3 Caustics（GPU Gems ch.2 的想法）
池底每個像素：取正上方的水面法線，把太陽光折射後打到池底；
用螢幕空間導數算「原面積 / 折射後面積」，比值 > 1 代表光被聚焦。
亮度依水深與相機距離淡出。

---

## 4. 光影（寫實化）

| 項目 | 做法 |
|---|---|
| 材質 | PBR：GGX + Smith + Schlick；Poly Haven / ambientCG 的 albedo / normal / roughness |
| 法線貼圖 | 不需要切線：螢幕空間導數的 cotangent frame（Schüler 2013） |
| 地形 | 沙 / 濕沙 / 草依水位與離岸距離混合，兩種尺度防重複；陡坡與高處換岩石、叢林 |
| 天空與環境光 | HDRI（equirect）；太陽方向取最亮像素；環境光 = 模糊 mip，粗糙反射 = 依粗糙度取 mip，Karis 解析式環境 BRDF |
| 陰影 | PCSS（16 點 blocker search + 16 點 Poisson），近景 cascade 16 點 PCF |
| SSAO | 12 個法線半球樣本，半解析度，3×3 模糊後乘回 |
| 後製 | Bloom（Jimenez 13-tap）、God rays、ACES、暖光冷影調色、FXAA、暗角 |
| 其他 | 高度霧（太陽方向偏暖）、車頭燈聚光燈、棕櫚葉與草的 vertex shader 擺動 |

### 4.1 舊繪圖碼接上新光影
遊戲物件仍是我 P3 的 `glBegin` / glu 繪圖。在 OpenGL compatibility profile 下，
Renderer 把 modelview 設成單位矩陣後呼叫舊函式，`legacy.vert` 把 `gl_ModelViewMatrix`
當 model matrix、`gl_Color` 轉線性當 albedo，配上同一支 `scene.frag`，
所以它們也有陰影、HDRI 光照、霧與水面倒影。下載的模型則在同一個位置用
`drawModelHere()` 取代原本的形狀。

### 4.2 高 DPI
螢幕 150% 縮放時，沒宣告 DPI aware 的程式會被 Windows 當圖片放大 → 模糊。
`SetProcessDPIAware()` 後，自己把每個 FLTK 元件的位置、大小、字級乘上 DPI 比例；
HUD 版面維持 96-dpi 單位，文字貼圖則以實際像素大小產生，一個 texel 對一個像素。

---

## 5. 效能分級與軟體備援

| 等級 | 內容 |
|---|---|
| High | 全部 |
| Medium | 4 點 PCF 陰影、無近景 cascade / SSAO / god rays、反射 1/3 解析度、遊戲物件不畫進陰影與倒影 |
| Low | 無陰影、無場景反射（只用天空貼圖）、無 bloom / caustics / FXAA |

- 啟動時：遊戲用獨顯 → High；內顯 → Medium；llvmpipe → Low。前 90 幀不評估，之後每 40 幀
  平均 > 45 ms 就降一級（Auto）。
- 實測（AMD Radeon 740M 內顯，1220×960）：

| | High | Medium | Low |
|---|---|---|---|
| 編輯器 | 約 23 FPS | 29.4 FPS | 29.4 FPS |
| 遊戲 | 約 17 FPS | 29.4 FPS | 28.9 FPS |

  （程式每秒最多重繪 30 次，所以 29.4 已是上限。）
- 沒有可用 GPU：子程序 `--glcheck` 試系統 OpenGL；版本 < 3.3 時，在 exe 旁建立 `software\`，
  放入程式副本與 Mesa 的 `opengl32.dll`、`libgallium_wgl.dll`，以完整路徑先載入後重新啟動
  （GDI 只會從程式資料夾或 System32 載入 opengl32）。llvmpipe 實測 GL 4.6，內部半解析度，約 1.4 FPS。

---

## 6. 驗收

| 方式 | 內容 |
|---|---|
| `--selftest` | 4 種曲線封閉、弧長、座標系、存讀檔、物理、Adaptive、車廂與輪架、新增刪除、前進後退與速度：12 項 PASS |
| `--c2test` | 曲線離控制點 1e-5、拖 (7, 2, −5) 實際移動 (7, 2, −5) |
| 截圖 | `--look / --chase / --press / --water / --shot`，每項功能開關前後對照（Gallery\ 為其中幾張） |

---

## 7. 已知限制

- 遊戲角色（企鵝、椰子蟹、椰子、茅草屋、B&M 車廂）需使用者從 Sketchfab 下載 glTF 後
  用 `modelprep` 轉換；未下載前使用 P3 的原始形狀。企鵝骨架動畫未做。
- High 在內顯上約 17~23 FPS，所以內顯預設 Medium。
- IBL 是近似版（mip 模糊），沒有預先計算 irradiance map 與 split-sum LUT。
- PCSS 讓高處物體（例如 loop）投在地上的細影子變得很淡，這是柔和陰影的物理結果。
- 軟體 OpenGL 只能保證「能跑」，約 1.4 FPS。

---

## 8. 參考資料
見 README.txt 第 8 節。

================================================================================
 熱帶島嶼雲霄飛車 + 潟湖水面    (Computer Graphics Project 3 + Project 4 整合)
 學號：B11415023
================================================================================

1. 摘要
--------------------------------------------------------------------------------
一座赤道小島，中央是潟湖，雲霄飛車繞著島跑、從潟湖上空交叉而過，也可以
貼著水面俯衝。P3 的曲線、軌道、列車功能全部保留（以我自己 P3 的程式為
基礎），P4 的三種水面生成與三種 GPU 渲染效果做在同一個場景的潟湖上。
畫面改成寫實風格：照片掃描的 PBR 貼圖、HDR 天空、即時陰影、bloom、
god rays、FXAA。另外附一個小遊戲 Save the Penguins（熱帶版）。

詳細的技術說明在 TechDoc.md。


2. 編譯與執行
--------------------------------------------------------------------------------
需求：Windows 10 / 11 x64、Visual Studio 2022、CMake 3.5 以上。

    cmake -S . -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
    build\Release\WaterSurface.exe

- 程式會自己往上找專案資料夾裡的 assets\ 與 Track Files\（資料夾名稱可含中文），
  shaders\ 與 opencv_world341.dll 由 CMake 複製到 exe 旁。
- 沒有可用顯示卡（OpenGL < 3.3，例如遠端桌面、VM）時，會自動改用 mesa\ 裡的
  Mesa llvmpipe 軟體 OpenGL（在 exe 旁建立 software\ 再重新啟動）。很慢但能跑。
- build\Release\modelprep.exe 是離線工具（見 4.6），平常不需要。


3. 操作說明
--------------------------------------------------------------------------------
滑鼠（World 視角）
  左鍵            選取 / 拖曳控制點（按住 Ctrl：上下移動）
  左鍵拖曳曲線    Interpolating C2 模式下直接拖曳曲線上的任一點
  右鍵拖曳        旋轉視角；Alt + 右鍵：平移；滾輪：縮放
  Shift + 左鍵    在潟湖丟一顆石頭（Wave 模式看得到漣漪）
  Sketch 開啟時   按住左鍵畫一圈，放開後變成軌道

右側面板
  Run / << / >>         開始停止 / 手動後退 / 前進
  ArcLength             等弧長移動（關掉時依曲線參數移動，速度不均）
  speed                 每一步走的距離
  World / Train / Top   自由視角 / 坐在第一節車上 / 俯視
  Spline Type           Linear、Cardinal Cubic、Cubic B-Spline、Interpolating C2
  Add / Delete Point    在選取的點與前一點的中間新增一點 / 刪除選取的點
  Load / Save / Reset   讀 / 存軌道檔（Track Files\，範例解答的格式）/ 回到預設軌道
  R+X R-X R+Z R-Z       旋轉選取控制點的方向（軌道的「上」）
  Physics               雲霄飛車物理（鏈條等速拉上第一個坡，之後能量守恆 + 摩擦）
  Adaptive              適應性取樣：顯示取樣點與片段數
  Light                 車頭燈（聚光燈）
  Insert Loop           在選取的控制點插入一個 loop
  Terrain               起伏地形（丘陵會讓開軌道，支柱自動貼地）
  Sketch                手繪軌道
  Branch / Switch       建立支線 / 下次到岔口時切換路線
  Water  Sine/HMap/Wave P4 水面生成方式：正弦波 / 高度圖 / 波動方程式
  Scene Refl            開：multi-pass 場景反射折射；關：只用天空環境貼圖（sky mapping）
  Caustics              池底光紋
  waves                 波浪高度（三種模式共用）
  Low / Med / High / Auto  畫質；Auto 依顯示卡選，太慢時自動降一級
  savePenguin           進入遊戲（遊戲按鍵在遊戲內按 H 或看 Tour）

命令列（截圖、驗收用，可組合）
  --selftest            不開視窗，用數字檢查 P3 功能（見 4.7）
  --c2test              檢查 Interpolating C2 與直接操作
  --cam world|train|top --at <弧長>  --look ex ey ez tx ty tz  --chase dx dy dz
  --water sine|hmap|wave  --skyonly  --nocaustics  --drop x z
  --quality low|med|high  --load <軌道檔>  --press <按鈕名稱>  --select <控制點>
  --sketch  --noterrain  --dim（黃昏，看車頭燈）  --software（強制軟體 OpenGL）
  --game --notour --run  --shot <檔名.bmp> [幀數]（畫完存檔後結束）


4. 功能清單與驗證方式
--------------------------------------------------------------------------------
4.1 P3 基本功能（Framework 與必要功能）
  - 看世界 / 俯視 / 坐車視角、地面、控制點新增刪除拖曳與顯示、存讀檔、燈光、
    Run 與手動前後、Cubic B-Spline 封閉軌道、列車沿軌道跑且方向正確、景物、
    速度滑桿。
  - 驗證：--selftest 的「closed curve」「save / load」「add / delete point」
    「forward / back / speed」「train orientation」，加上截圖。

4.2 P3 Advanced
  - Arc-length 參數化（10）：u→s 對照表（每段 64 個樣本），s→u 二分搜尋 + 內插。
    驗證：等弧長每步距離的變異 0.8%，依參數移動時 45.8%。
  - 平行鐵軌 + 枕木（10）：沿局部 (right, up) 偏移掃出鋼軌；枕木依弧長等距
    （ArcLength 關掉時改成依參數等距，看得出不均勻）。
  - 多節車廂（5）、真實車輪（5）：每節前後各一組輪架，各自取軌道座標系
    （過彎時相對車身轉動），車身擺在兩輪架之間。驗證：車廂間距誤差 0、
    車身中心正好在兩輪架中點。
  - 簡單物理（5）：v = sqrt(2(E − g·y))，第一個坡鏈條等速，摩擦遞減。
    驗證：高度與速度的相關係數 −0.72（越低越快）。
  - Adaptive sampling（10）：切線、上方向轉角或離弦距離超過門檻就遞迴細分。
    驗證：1842 段 vs 均勻 8128 段。

4.3 P3 Bells and Whistles
  - Insert Loop（改善 UI）、超誇張軌道（8 字形 + 5 插槽 19 種元素）、
    Branch / Switch、Interpolating C2 + 直接操作（--c2test）、Sketch、
    車上的人下坡舉手、車頭燈（shader 聚光燈，--dim 看得清楚）、
    支撐結構（交叉處不穿軌）、非平坦地形、Save the Penguins 遊戲。
  - 依使用者要求移除：隧道（洞穴）、冒煙、櫻花拱門。
  - 自創：水上雲霄飛車 —— 軌道跨過 / 貼著潟湖，水面即時反射列車，
    Wave 模式下列車貼水面經過會激起漣漪（Track Files\lagoon_skim.txt）。

4.4 P4 水面生成
  - Height maps（10）：assets\heightmap 的 200 張動畫高度圖，做成 texture
    array，相鄰畫格內插，兩層不同縮放 / 速度 / 方向疊加，vertex shader 位移。
  - Sine waves（20）：8 組 Gerstner 波（GPU Gems ch.1），深水色散決定速度，
    「waves」滑桿調振幅。
  - Wave equation（30）：256×256 RG32F 兩張貼圖 ping-pong，Verlet 積分 + 阻尼，
    池岸遮罩固定；漣漪來源：Shift + 點水面、列車貼水面、細雨。

4.5 P4 GPU 渲染
  - Sky mapping 反射折射（30）：Scene Refl 關掉時，反射取 HDRI 天空，折射光線
    打到假想的沙底（貼圖），不讀場景畫面。
  - Multi-pass 場景反射折射（30）：鏡像攝影機 + clip plane 畫反射，主畫面的
    顏色與深度當折射來源，依水面法線扭曲、依水厚度吸收（Beer–Lambert），
    Fresnel 混合。
  - Caustics（30）：池底每個像素把太陽光經水面法線折射，算光束面積比
    （集中 = 亮）。截圖比較 Caustics 開 / 關可見網狀光紋。

4.6 寫實化與效能
  - PBR（GGX）+ HDRI 環境光、PCSS 柔和陰影 + 近景 cascade、SSAO、HDR + ACES、
    bloom、god rays、FXAA、高度霧、暖光冷影調色、棕櫚葉與草隨風擺動。
  - 畫質分級：內顯（AMD Radeon 740M）Medium 約 29.4 FPS（程式每秒最多重繪 30 次）。
  - 遊戲裡的小水池與釣魚點用同一支水面 shader（波紋、天空反射、水深吸收），
    地面在水池處自動挖成平底窪地。
  - 遊戲物件可換成下載的寫實模型：tools\modelprep 把 glTF 減面、縮放後存成
    assets\models\<名稱>\<名稱>.mesh；沒有模型檔時用原本的形狀。

4.7 自動驗收
  build\Release\WaterSurface.exe --selftest   → 12 項全部 PASS
  build\Release\WaterSurface.exe --c2test     → 曲線通過控制點、拖曳量正確


5. 曲線種類
--------------------------------------------------------------------------------
每段用 P[i-1] P[i] P[i+1] P[i+2]，索引取 mod n，所以永遠封閉。
  Linear           (1−t) P[i] + t P[i+1]
  Cardinal Cubic   Catmull-Rom 型，tension 0.5，C1，通過控制點
  Cubic B-Spline   uniform cubic B-spline，C2，逼近控制點（預設）
  Interpolating C2 解循環三對角方程 Q[i-1] + 4Q[i] + Q[i+1] = 6P[i]，C2 且通過控制點
控制點的 orient 用同一組權重內插，當作軌道的「上」方向。


6. 重要技術細節（詳見 TechDoc.md）
--------------------------------------------------------------------------------
  - 列車座標系：forward = 切線，right = forward × orient（內插），up = right × forward，
    所以 loop 上不會翻。
  - 繪圖：shader 式 renderer（Renderer.cpp），流程：陰影 → 平面反射 → HDR 主畫面 →
    折射複本 → SSAO → 水面 → bloom / god rays → tone mapping + FXAA。
  - 舊的 glBegin 繪圖碼（遊戲物件）在 OpenGL compatibility profile 下透過
    legacy.vert + scene.frag 也吃到新的光影、陰影與霧。
  - 高 DPI：程式宣告 DPI aware，自己把 FLTK 介面放大，畫面與文字不再模糊。


7. 對 framework 的非標準修改
--------------------------------------------------------------------------------
  - 新增 Renderer.H/.cpp、shaders\*、tools\modelprep.cpp、tools\make_sounds.py。
  - 以我自己的 P3（Game / Layout / Sound / Terrain / Track 等）為基礎合併進課程的
    WaterSurface 骨架；AssetPath.H 改用寬字元 API 找資料夾。
  - TrainView::draw 改為呼叫 Renderer；地面、天空、景物、水面改由 shader 繪製。
  - CMake：/utf-8、opengl32 / glu32 延遲載入（為了 Mesa 備援）、複製 shaders 與 dll。
  - 雪地主題全部改成熱帶：雪人→椰子蟹、汽油罐→椰子、冰屋→茅草屋、暴風雪→熱帶暴雨。


8. 第三方程式碼與素材（References / Third-party）
--------------------------------------------------------------------------------
程式庫
  FLTK 1.3.5 (LGPL + static linking exception)、glad (MIT / public domain)、
  GLM 0.9.8.5 (MIT)、OpenCV 3.4.1 (BSD)：課程骨架附帶
  tinygltf (MIT, https://github.com/syoyo/tinygltf) 與其附帶的 stb_image / json.hpp
  meshoptimizer (MIT, https://github.com/zeux/meshoptimizer)
  Mesa 26.3.1 llvmpipe (MIT, https://github.com/pal1000/mesa-dist-win)
素材
  HDRI kloofendal_38d_partly_cloudy_puresky — Poly Haven (CC0)
  貼圖 coast_sand_01、damp_sand、rock_boulder_dry、palm_tree_bark、
       weathered_brown_planks、metal_plate — Poly Haven (CC0)
  貼圖 Grass004 — ambientCG (CC0)
  字型 jf open 粉圓 2.1 — justfont (SIL OFL 1.1，assets\fonts\OFL-jf-openhuninn.txt)
  圖示 Lucide (ISC)
  音效：tools\make_sounds.py 程式合成（無外部錄音）
  遊戲模型（若已下載，皆為 Sketchfab CC Attribution，需署名）：
       African penguin (Spheniscus demersus) — Major
       Coconut Crab Birgus latro — Western Australian Museum
       Coconut — matousekfoto
       Hut with Thatched Pointed Roof — rhcreations
       B&M winged coaster train — -French-toast
演算法參考
  GPU Gems ch.1 (Finch) Effective Water Simulation from Physical Models
  GPU Gems ch.2 (Guardado & Sánchez-Crespo) Rendering Water Caustics
  GPU Gems 2 ch.18 (Kryachko) Using Vertex Texture Displacement for Realistic Water
  NVIDIA Vertex Texture Fetch Water sample
  GPU Gems 3 ch.13 (Mitchell) Volumetric Light Scattering as a Post-Process（god rays）
  Narkowicz 2015 ACES Filmic Tone Mapping；Jimenez 2014 bloom 降採樣濾波
  Karis 2014 解析式環境 BRDF；Schüler 2013 cotangent frame；Lottes 2009 FXAA
  Fernando 2005 PCSS；Crytek SSAO
================================================================================

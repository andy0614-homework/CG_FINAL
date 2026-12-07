---
name: andy-music
description: 音效與背景音樂規則，避免奇怪的電子音。網頁、遊戲、影片需要音效（SFX）、背景音樂（BGM）、聲音、配樂時使用。優先用免費授權的真實音檔，必須合成時只用柔和波形加音量包絡。音檔下載流程用 andy-browser，授權記錄方式依 andy-math，下載檔案的掃描用 andy-security。
disable-model-invocation: false
---

# 音效與音樂

目標：聲音要自然、耐聽、不突兀。不要出現原始方波或鋸齒波直接輸出的刺耳電子嗶聲。

## 選擇順序

1. 先找現成音檔：免費且授權明確的音效或音樂，可用授權與排除條件依 `andy-math` 流程第 3 步。
2. 找不到合適的，才用 Web Audio API 合成，並遵守下方「合成規則」。
3. 背景音樂預設不加。使用者明確要求時才加，且必須提供靜音開關。

## 找現成音檔

下列來源來自使用者提供的整理，內容未經查證。使用前依 `andy-check-tech` 確認仍在維護、授權仍有效。

| 用途 | 來源 | 備註 |
| --- | --- | --- |
| 音效 | Lumina SFX、Real SFX（Clipwing）、earshot、Free Sound Effects Finder（MCP Market） | Skill 或工具形式，需先確認安裝方式與授權 |
| 音效補充 | Openverse API | 免 API Key，各素材授權不同，必須逐檔確認 |
| 背景音樂 | ACE-Step 1.5、openchatcut-music | 生成式，部分需外部服務或付費，先告知使用者 |

規則：

1. 下載流程依 `andy-browser`，檔案先存 `.claude/temp/`，依 `andy-security` 二審查，確認要用再放進 `src/<專案名>/src/assets/audio/`。
2. 每個音檔記下來源與授權，寫進音檔同資料夾的 `LICENSES.md`（格式見 `andy-math`）。
3. 授權不明的素材不使用。
4. 需要署名的授權（CC BY），畫面或文件中必須署名。
5. 音檔格式優先 `ogg` 或 `mp3`，單一音效小於 100 KB。

## 合成規則（Web Audio API）

1. 波形只用 `sine` 與 `triangle`。需要明亮感時，用 `triangle` 加低通濾波（`BiquadFilterNode`，`lowpass`，截止頻率約 1200 到 3000 Hz）。禁止直接輸出 `square` 與 `sawtooth`。
2. 每個聲音必須有音量包絡，不可直接設定固定音量後硬開硬關：
   - 起音（attack）：用 `linearRampToValueAtTime` 在 5 到 15 ms 內升到目標音量。
   - 衰減（decay）：用 `exponentialRampToValueAtTime` 降到 `0.0001`，時間 80 到 400 ms。
   - 衰減結束後才呼叫 `stop()`，避免「啪」的爆音。
3. 音量要小：單一音效的 `gain` 峰值不超過 `0.15`，背景音樂不超過 `0.05`。
4. 音高使用音階，不用隨意頻率。預設用大調五聲音階（C 大調：C、D、E、G、A），計分、升級、成功用往上的音，失敗、碰撞用往下的音。
5. 長度要短：互動回饋 60 到 250 ms。失敗音可到 400 ms，但必須是下滑加衰減，不是長嗶聲。
6. 碰撞、失敗類音效可以用短的帶通濾波雜訊加低頻 `sine` 下滑，不用鋸齒波。
7. 同一個音效連續觸發時，音高可隨機偏移正負 3%，避免機械感。

範例（成功提示，C 大調上行兩音）：

```typescript
const FILTER_CUTOFF_HZ: number = 2000;
const SILENT_GAIN: number = 0.0001;
const ATTACK_SECONDS: number = 0.01;
const STOP_PADDING_SECONDS: number = 0.02;

interface NoteOptions {
	frequency: number;
	startTime: number;
	duration: number;
	peakVolume: number;
}

export function playNote(audioContext: AudioContext, options: NoteOptions): void {
	const oscillator: OscillatorNode = audioContext.createOscillator();
	const filter: BiquadFilterNode = audioContext.createBiquadFilter();
	const gain: GainNode = audioContext.createGain();
	oscillator.type = 'triangle';
	oscillator.frequency.value = options.frequency;
	filter.type = 'lowpass';
	filter.frequency.value = FILTER_CUTOFF_HZ;
	gain.gain.setValueAtTime(SILENT_GAIN, options.startTime);
	gain.gain.linearRampToValueAtTime(options.peakVolume, options.startTime + ATTACK_SECONDS);
	gain.gain.exponentialRampToValueAtTime(SILENT_GAIN, options.startTime + options.duration);
	oscillator.connect(filter);
	filter.connect(gain);
	gain.connect(audioContext.destination);
	oscillator.start(options.startTime);
	oscillator.stop(options.startTime + options.duration + STOP_PADDING_SECONDS);
}

const NOTE_C5_HZ: number = 523.25;
const NOTE_G5_HZ: number = 783.99;
const NOTE_GAP_SECONDS: number = 0.08;
const NOTE_DURATION_SECONDS: number = 0.12;
const NOTE_PEAK_VOLUME: number = 0.12;

export function playSuccess(audioContext: AudioContext): void {
	const now: number = audioContext.currentTime;
	playNote(audioContext, {
		frequency: NOTE_C5_HZ,
		startTime: now,
		duration: NOTE_DURATION_SECONDS,
		peakVolume: NOTE_PEAK_VOLUME,
	});
	playNote(audioContext, {
		frequency: NOTE_G5_HZ,
		startTime: now + NOTE_GAP_SECONDS,
		duration: NOTE_DURATION_SECONDS,
		peakVolume: NOTE_PEAK_VOLUME,
	});
}
```

失敗音參考值：`sine`，從 G4（392 Hz）用 `exponentialRampToValueAtTime` 在 300 ms 內下滑到 C4（261.63 Hz），峰值 `0.1`，衰減 350 ms 降到 `0.0001`。G4、C4 都取自合成規則第 4 項的 C 大調五聲音階，改音高時也從該音階取音，不用隨意頻率。

## 瀏覽器限制

1. `AudioContext` 必須在使用者操作（點擊、按鍵）時建立，並呼叫 `resume()`，否則可能無聲。
2. 使用者沒有互動前不自動播放任何聲音。使用者要求「一打開就播」時，說明瀏覽器會擋，改成第一次點擊或按鍵時開始播放。
3. 必須提供靜音開關，狀態存進 `localStorage`，預設沿用使用者上次的選擇。
4. 分頁進入背景時（`visibilitychange`），暫停背景音樂。

## 自我檢查

交付前逐項確認：

1. 沒有 `square` 或 `sawtooth` 直接輸出。
2. 每個音效都有起音與衰減，沒有爆音。
3. 音量沒有突然很大，峰值在上限內。
4. 有靜音開關，且靜音真的生效。
5. 外部音檔的來源與授權已記錄。
6. 實際聽過或請使用者試聽。Claude 無法聽音，不可宣稱「聽起來很自然」，只能說明已套用哪些規則。

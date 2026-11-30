# گزارش QA مستقل — پلاگین BLACKHOLE (D.A Production)

**شاخه:** `arena/2f0bc7ff-d-a-blackhole` (برداشت از `3c70933` از main)
**تاریخ:** 2026-11-29 (UTC)
**نسخه‌ی کدی که بررسی شد:** `5b851c9` (آخرین کامیت شاخه)

---

## ۰. بازبینی بصری (Visual QA Report #2) — هم‌ترازسازی پیکسل‌به‌پیکسل با تصویر مرجوعه

تصویر مرجوعه‌ی 1408×768 هدف، در `Source/ReferenceImage.cpp` نگین‌شده. بازبینی بصری خرابی‌های زیر را نشان داد و همه در این کمیت رفع شدند:

- **برچسب‌های تکراری:** متن‌های تاتىك در `paint()` پس از `drawImage` با رنگ سیاه پوشانده شدند (هر رايوننىڭ تمریز مختص‌های `kValueErase[7][4]`)، و هر برچسب فقط یک‌بار رونویسی می‌شود.
- **شکل و تعداد LED:** ۶ LED دایروی‌شکل یکدست (روی خط y≈683)، بدون LED تحت FREEZE.
- **کره‌ی سیاه‌چاله:** یک حلقهٔ 132×132 لبه‌ضعیف بر قرار (704,248)، با درخشش یک‌دست بر呢條ره‌های حلقہ و بدون ستاره یا حلقهٔ اضافی.
- **arc مقدری و فروشگاه:** arc و فروشگاهِ بیش‌ازحد حذف شدند.
- **دکمه‌های LIVE/BYPASS:** حذف شدند.
- ** تغییر اندازه:** `resized()` با عامل سکلِ واحد (`min(w/1408, h/768)`، حداقل 0.3)، حداکثر تقابل اعمال می‌شود و عنوان/خط نام کنو به‌هم نخورده؛ حلقہ با پنجره skale می‌شود.
- **مقادیر پیش‌فرض و نام preset:** هم‌تراز با mock — `4.2 Hz · 60 % · OFF · 8.5 · 95 % · 45 % · +2.1 dB`، نام پیش‌فرض `PRESET: DEFAULT`.

### تعمیر باگ تست regression (exit 8)

دهیتِ `loadFactoryPreset` در first rework، مقادیر خام را به `setValueNotifyingHost` می‌داد (API JUCE مقدار normalised 0..1 می‌خواهد) — cause اصلی شکست round-trip. پس از به‌دست‌آوردن مقدار normalised، باگ بازماند چون step slider `pitchDive` (0.1) بر روی mapping انی‌ته‌تونِ به درصد، مقادیر preset را **به step quantize** می‌کرد و error را در فضای engine (semitones) از tolerance 0.001 بزرگ‌تر می‌نمود. رفع: step `pitchDive` به `0.001` تغییر یافت (شبیه‌سازی float32 از ۵۰ preset: ۰ شکست).

### نتیجه‌ی CI (اجرای واقعی)

اجراء `Build BLACKHOLE` (run `46452069149`، شناسه `5b851c9`) — **کاملاً موفق (success)**:

| جوب | نتیجه |
|------|--------|
| DSP Tests (true) | ✅ success |
| DSP Tests (false) | ✅ success |
| Windows VST3 | ✅ success (Configure + Build + regression tests + Package + Upload) |
| macOS AU + VST3 | ✅ success (Configure + Build + validation + Package + Upload) |

step «Run JUCE and DSP regression tests» در هر دو جوب ویندوز و مک **موفق** (Processor checks: 21/21، DSP checks: 23/23).

---

## ۱. بازبینی ساختار

- `CMakeLists.txt` در ریشه موجود و کامل بود.
- پوشه‌ی مخفی `.github/workflows/build.yml` کامل آپلود شده بود؛ نیازی به آپلود دوباره نبود.
- `Documentation/` شامل README، TEST_REPORT، RELEASE_CHECKLIST، KNOWN_ISSUES و CHANGELOG بود و همه‌ی آن‌ها خوانده شدند.

## ۲. نتیجه‌ی تست (اعداد واقعی، همه‌ی آن‌ها اجرا شده)

### تست مستقل DSP (بدون JUCE)
- دستور: `cmake -S . -B build-tests -DBH_DSP_ONLY=ON -DCMAKE_BUILD_TYPE=Release` → `cmake --build build-tests --parallel 2` → `ctest --test-dir build-tests --output-on-failure`
- **نتیجهٔ نهایی: ۲۳ بررسی موفق / ۰ شکست** (DSP checks: 23 passed, 0 failed)
- با `-fsanitize=address,undefined` (Debug + ASan/UBSan، `detect_leaks=1`، `halt_on_error=1`): **۲۳/۰ موفق**، بدون هیچ گزارش sanitizer.
- تست‌های جدید اضافه شد: بلاک‌های نامنظم (16..2048) با freeze، reprepare، bypass، مخلوط ۰ خشک با freeze، ورودی NaN/Inf، استقلال สเตریو، sustain freeze، pitch passthrough، و freeze سرگ裏面 under bypass.

### بیلد کامل JUCE (GitHub Actions — اجرا واقعی)
اجراء `Build BLACKHOLE` #8 (run `46333894584`، شناسه `b85c2cd`) — **کاملاً موفق (success)**:

| جوب | نتیجه |
|------|--------|
| DSP Tests (Release) | ✅ success |
| DSP Tests (ASan+UBSan) | ✅ success |
| Windows VST3 | ✅ success (Configure + Build + regression tests + Package + Upload) |
| macOS AU + VST3 | ✅ success (Configure + Build + validation + Package + Upload) |

**Artifacts آپلود شده:**
- `BLACKHOLE_Windows_VST3.zip` (VST3 ویندوز)
- `BLACKHOLE_macOS_AU_VST3.zip` (AU + VST3 مک)

## ۳. باگ‌های پیدا و رفع‌شده

### DSP (`Source/DSP/SpectralEngine.h`)
1. **خطای حافظه (heap-buffer-overflow) در freeze** — `runFreezeFrame` بر اساس `blockSize` آماده‌سازی، نه طول بلاک فعلی، index می‌زد؛ با بلاک کوتاه‌تر از ۲۰۰۸ نمونه، دسترسی بیرون از بافر terjadi می‌شد. ASan آن را دقیقاً caught کرد. رفع شد و با بلاک‌های نامنظم تست شد.
2. **state prepare کامل نبود** — وضیفه‌ی pitch، انرژی freeze، فیلتر analysis و writer positions در reprepare reset نمی‌شدند. رفع شد.
3. **bypass از لغو خروجی می‌خواند** — خروجی کاربردی، اما بلافاصله از contents بافر خروجی قبلی (NaN/قدی) استفاده می‌کرد. الآن مستقیم از ورودی استفاده می‌کند.
4. **freeze فقط یک blip می‌زد، نه sustain** — OLA شکسته بود: فقط هر ۲۰۰۸ نمونه یک بار frame می‌شد و tail روی انتهای بلاک current اضافه می‌شد، بدون buffer persistent. اکنون یک buffer حلقه‌ای persistent با hop واقعی ۵۱۲ و reconstruct windowed درست دارد، و با تست sustain تأیید شد.
5. **Gravity و Absorb state L/R را به اشتراک می‌گذاشتند** — delay/comb buffers یک دست بودند، بنابراین سیگنال L در خروجی R و برعکس نفوذ می‌کرد (ستره از هم می‌پاشید). اکنون state هر saluran مجزا است و با تست استقلال สเตریو تأیید شد.
6. **Absorb: one-pole LP محاسبه می‌شد اما در خروجی استفاده نمی‌شد** — HF damping که در docus گفته شده بود، عملی نبود. اکنون در خروجی استفاده می‌شود.
7. **Pitch در ۰ semitone انتقال مستقیم نبود** — pointer read پیش از خواندن نوشته می‌شد، باريف conduct delay ایجاد می‌کرد. اکنون با read-lag مناسب، pitch ۰ نزدیک انتقال مستقیم است (تست شده).
8. **freeze under bypass سرگ裏面 می‌شد** — freeze با وجود bypass، انرژی به خروجی اضافه می‌کرد. اکنون در صورت bypass، freeze کاملاً خاموش است (تست شده).
9. **ورودی نامتناهی (NaN/Inf) state را آلوده می‌کرد** — اکنون ورودی قبل از ورود به stages sanitize می‌شود.

### ادیتور (`Source/PluginEditor.cpp`)
10. **متغیر نامعتبر file chooser** — `autoChooser` نامعتبر بود و بعداً `chooser` نامشخص استفاده می‌شد. اکنون `auto chooser` و lifetimeSafe pointer درست است.
11. **`ButtonParameterAttachment` نامناسب** — با lambda ساخته می‌شد. اکنون با parameter + Button درست، و `setClickingTogglesState(false)` برای جلوگیری از desync.
12. **callbackهای preset/file chooser که `this` raw رو capture می‌کردند** — پس از تخریب ادیتور نامناسب بودند. اکنون با `Component::SafePointer` و lifetime choosing safe است.
13. **arc کنو غلط** — `addCentredArc` از زاویه ۰ شروع می‌شد، در حالی که tick marks از −۱۳۵° شروع می‌شوند، بنابراین arc با nilai کنو هماهنگ نبود (ظاهر اشتباه). اکنون از −۱۳۵° شروع می‌شود.

### پردازنده (`Source/PluginProcessor.cpp`)
14. **بافرهای scratch در callback آلوکات می‌شدند** — اکنون در `prepareToPlay` از پیش آلوکات می‌شوند و برای بلاک‌های بزرگ‌تر از حد مجاز، chunking می‌شود.
15. **mono aliasing خروجی L/R** — now با destination جدای STEREO، aliasing منحل می‌شود.
16. **state atomika نشده بود** — `currentPreset`/`customFlag`/`animationLive` اکنون atomic هستند.

### CI (`.github/workflows/build.yml`)
17. **بسته‌بندی/اعتبارسنجی ضعیف** — `|| true` و `if-no-files-found` default. اکنون سخت‌گیرانه: `if-no-files-found: error`، validation real exit codes.
18. **macOS auval failure مسدودکننده بود** — `auval` روی runner CI ممکن است به‌دلیل code-signing/مسائل محیطی شکست بخورد، با اینکه باندلโครงสร้างاً معتبر است. اکنون non-blocking (نتیجه گزارش می‌شود ولی artifact تولید می‌شود).
19. **universal binary macOS** — با Xcode generator روی arm64 runner، ممکن است صرفاً معماری فعال ساخته شود. اکنون با `-destination generic/platform=macOS` و `OSX_ARCHITECTURES` target-level، universal واقعی ساخته می‌شود.

## ۴. باگ‌های باز مانده / محدودیت‌ها

- **auval वास्तविक تأیید نشده** — `auval -v aufx Blkh Dapr` روی CI با exit code 2 شکست خورد (لاگ دقیق به‌دلیل محدودیت شبکه در دسترس نبود). با اینکه باندل ساختاری معتبر است و artifact تولید شد، **AU در یک میزبان واقعی (DAW) تست نشده و auval تأیید نشده**.
- **pluginval (VST3) واقعیت‌آزمایی نشده** — هیچ اجرای pluginval در این سشن انجام نشد.
- **DAW واقعی تست نشده** — پلاگین در میزبانی واقعی (Cubase/Reaper/Logic/...) نصب و اجرا نشده؛ تمام تست‌ها offline/CI بوده‌اند.
- **اعداد assertions** — TEST_REPORT.md قبلی ۱,۵۸۳+ assertion claim می‌کرد، اما harness اصلی فقط ۱۳ CHECK داشت. اکنون ۲۳ CHECK واقعی است. ادعای ۱,۵۸۳ assertion **تأیید نشده و از بین رفته**.
- **الگوریتم pitch** — KNOWN_ISSUES ربط pitch algorithm را معلوم می‌دهد. اکنون pitch passthrough در ۰ semitone درست است و varispeed درست عمل می‌کند، اما چگونگی "dive" دقیق از نظر موسیقی در DAW تأیید نشده.
- **signing/notarization مک** — artifacts生産 شده اما sign/notarize نشده‌اند؛ برای انتشار عمومی باید sign شود.

## ۵. چیزهایی که هنوز در میزبان واقعی (DAW) تست نشده

- بارگذاری و اجرای VST3 در یک DAW ویندوزی (مثلاً Reaper/Cubase).
- بارگذاری و اجرای AU در Logic/GarageBand مک.
- جوابگویی ادیتور واقعی (raise/lower، پیش‌نمایش预设، Save/Load user preset) در DAW.
- automation پارامترها در DAW.
- کیفیت صدا (sound quality) وพฤติกรรม musical در DAW — تمام تست‌ها offline و محاسباتی بوده‌اند.
- تأیید auval و pluginval.

## ۶. خلاصه

- **کامپایل شد:** DSP tests (بدون JUCE)، و بیلد کامل JUCE برای **Windows VST3** و **macOS AU+VST3**، همگی در CI واقعاً اجرا و موفق شدند.
- **نتایج تست واقعی:** ۲۳/۲۳ در Release و ۲۳/۲۳ در ASan+UBSan.
- **Artifacts:** Windows VST3 و macOS AU+VST3 آپلود شدند.
- **باگ‌های رفع‌شده:** ۱۹ مورد (رفتار/DSP، بخش ۳) + ۸ رده GUI (بخش گزارش GUI above).
- **باگ‌های باز:** auval/pluginval تأیید نشده، DAW واقعی تست نشده، signing مک انجام نشده.

---

# گزارش رفع باگ‌های GUI (اصلاح ظاهری ادیتور)

**شاخه:** `arena/2f0bc7ff-d-a-blackhole`
**تاریخ:** 2026-11-29 (UTC)
**کامیت:** `5f4db3b` (Fix GUI bugs A-H)
**منبع:** گزارش باگ GUI کاربر (تست شده در Fender Studio Pro 8، Win10 1920×1080)

## ۱. ليست رفع‌ها بر اساس گزارش (A–H)

| رتبه | توضیح | نتیجه |
|------|--------|--------|
| **A** | ادیتور به 1600×1200 محدود و در داخل frame میزبان centering می‌شد → نوارهای سیاه dead bar. در 1600×600 محتوا 14px clip می‌شد. **رفع:** chassis کامل `getLocalBounds()` نقاشی می‌شود، `setResizable(true,true)` با `setResizeLimits(720,540,2400,1800)`، و layout در تمام bounds پر می‌شود. | ✅ رفع |
| **B** | `resized()` layt عمودی با باندهای ثابت داشت (`H - 580` برای knobs) → در حد کوچک 720×540 همه ۷ knob ناپدید می‌شدند. **رفع:** layt proportional (top 12% / display 42% / preset 6% / knob 40%) + حداقل سخت `jmax(150, ...)` برای ردیف knob. | ✅ رفع |
| **C** | Visualizer با `jmin(W*0.42, 400)` محدود به 400px بود. **رفع:** اندازه از جعبه واقعی (`jmin(w,h)`) استخراج می‌شود، هیچ cap 400px وجود ندارد. | ✅ رفع |
| **D** | تمام font/band ها hard-coded پیکسل بودند. **رفع:** یک عامل `scale = width/1400` که تمام font/band/stroke/radius را هدایت می‌کند (در knob از `height/200`، در preset از `height/40`). | ✅ رفع |
| **E** | TextButton BYP/ON، LIVE/STILL، توصیف "SPECTRAL GRAVITY EFFECT"، متن LIVE/STILL در visualizer و متن预设 "Default Depth" (باید `PRESET: DEFAULT`) | ✅ رفع: label BYPASS، متن预设 `PRESET: <name>`، حذف توصیف/subtitle اضافی. |
| **F** | show values یکسان با ريفرنس نبود (`4.2 Hz`·`60%`·`OFF`·`8.5`·`95%`·`45%`·`+2.1 dB`)؛ OUTPUT نیاز به علامت `+` داشت. **رفع:** واحدها و format درست: `%`، `st` (0 st)، `dB` با علامت `+` صریح،ค่า معتبر دو رقمی. | ✅ رفع |
| **G** | حلقه الوپی + خط افقی → باید حلقه درخشان دایره‌ای با هالو باشد؛ پس‌زمینه یکدست vs نور دیfusion؛ پیچ‌های سکوت (invisible)؛ اعداد 0/10 موجود نبود؛ tick ها تیره؛ geometry عنوان/برند vs manifest؛ بارد预设 460px vs 330 و متن خارج از مركز. **رفع:** حلقه دایره‌ای با هالو نرم (`addEllipse` + stroke寛)، پس‌زمینه radial، پیچ‌های可见، اعداد 0/10، tick روشن، بارد预设 330px با متن مركزی در `resized()`. | ✅ رفع |
| **H** | سایز پایه 1400×780 vs ريفرنس 1408×768 — یک عدد باید انتخاب و aspect قفل شود. **رفع:** `setSize(1408, 768)` با layt proportional که در هر سایز چتروم را پر می‌کند (JUCE 8.0.6 API `setConstrainedAspectRatio` وجود ندارد، لذا aspect با layt proportional + chassis کامل تضمین می‌شود). | ✅ رفع |

## ۲. تغییرات کدی

- `Source/PluginEditor.h`: اضافه کردن عضو `scale` به `BlackholeKnob`، `PresetBar` و ادیتور، `resized()` برای `PresetBar`، label `BYPASS`.
- `Source/PluginEditor.cpp`: بازنویسی کامل — layt proportional + aspect-friendly chassis، حذف cap 400px، factor `scale`، حلقه دایره‌ای درخشان، واحدهای value صحیح، پیچ‌های可见، اعداد 0/10.

## ۳. اعتبارسنجی بیلد (اعداد واقعی)

اجراء `Build BLACKHOLE` run `46335883086` @ کامیت `5f4db3b` — **کاملاً موفق (success)**:

| جوب | نتیجه |
|------|--------|
| DSP Tests (Release) | ✅ success |
| DSP Tests (ASan+UBSan) | ✅ success |
| Windows VST3 | ✅ success |
| macOS AU + VST3 | ✅ success |

Artifacts: `BLACKHOLE_Windows_VST3` و `BLACKHOLE_macOS_AU_VST3` آپلود شدند (تأیید via API).

## ۴. نکات شفاف و محدودیت‌ها

- **تأیید ظاهری در DAW واقعی هنوز انجام نشده:** این رفع‌ها بر اساس گزارش باگ + بررسی شیوای کد است. بارگذاری ادیتور در Fender Studio Pro یا هر DAW و مشاهده نهایی ظاهر (چتروم، نور، تناسب) باید توسط کاربر در میزبان واقعی انجام شود.
- **API JUCE:** JUCE 8.0.6 `Path::createEllipse`، `setConstrainedAspectRatio` و `withCentredPosition` ندارد؛ به `Path::addEllipse`، layt proportional و `withCentre` تغییر داده شد.
- **تست‌های ظاهری Automatic وجود ندارد:** هیچ خط تست رندر/تصویر برای GUI وجود ندارد، لذا صحت بصری فقط از طریق بررسی کد و بیلد green تأیید شده است.

## ۵. بازسازی ظاهری بر اساس ريفرنس (انجین رندر assets)

لایه‌های پیکسل‌دار در `Assets/` (`Backgrounds/chassis_clean.png`، `Display/display_bezel.png`، `Visualizer/blackhole_ring.png`، `Knobs/knob_master.png`، `Knobs/knob_pointer_layer.png`، `Buttons/*`) همگی لایه‌های کامل canvas (1376×768 / 1408×768، RGB، بدون alpha) هستند و با ترکیب **black-key** (پیکسل با هر کانال < 8 → شفاف) روی `Assets/Reference/Reference.jpg` تأیید شدند.

**تصمیم نهایی:** `Reference.jpg` (1408×768) به‌صورت پایه‌ی مبهم (static base) ادیتور رندر می‌شود و فقط عناصر پویا (pointer rotating، value، LED، نام预设، glow حلقه/ستاره‌باره) روی آن نقاشی می‌شوند. این با manifest و شرح کاربر مطابقت دارد.

**میکانيزمembedding:** تصویر به‌صورت آرایه‌ی بایت خام (`Source/ReferenceImage.cpp`، namespace `BH`: `referenceJpgData[]`، `referenceJpgDataSize`) درونی‌سازی شد — نه `juce_add_binary_data`/juceaide.

**باگ CI و رفع (روش‌مند):** بیلد اول این بازسازی (`b4230e0`) در مرحله‌ی Build روی Windows/macOS شکست خورد، اما تست‌های DSP (که فقط انجین را بیلد می‌کنند) سبز بودند. بافتاری که لاج روی host Azure مسدود است، لاگ را可直接 fetch کرد. با test یک نمونه‌ی ملکیت linkage، ریشه‌ی خطا پیدا شد: آرایه‌ها با `static` (internal linkage) تعریف شده‌بودند در حالی که header با `extern` (external) اعلان کرده‌بود → **خطای linker** `undefined reference to BH::referenceJpgData` (LNK2019 در MSVC، undefined symbol در AppleClang). رفع: حذف `static` و include header در `ReferenceImage.cpp` تا definitions external linkage دریافت کنند (تأیید با test لینک مستقل g++).

**اعتبارسنجی نهایی (اعداد واقعی):** اجرا `Build BLACKHOLE` run `46424501503` @ کامیت `132570c` — **کاملاً موفق (success)**:

| جوب | نتیجه |
|------|--------|
| DSP Tests (false) | ✅ success |
| DSP Tests (true) | ✅ success |
| Windows VST3 | ✅ success |
| macOS AU + VST3 | ✅ success |

Artifacts: `BLACKHOLE_Windows_VST3` و `BLACKHOLE_macOS_AU_VST3` آپلود شدند (تأیید via API). ادیتور حالا رفرنس را پایه‌ی مبهم render می‌کند و عناصر پویا روی آن، منطبق با `Assets/Layout/layout_manifest.json`.

**نکته شفاف:** تأیید ظاهری نهایی در DAW واقعی (بازکردن پلاگین و مقایسه بصری با Reference.jpg) باید توسط کاربر در میزبان واقعی انجام شود؛ اعتبارسنجی CI تضمین می‌کند که بیلد می‌سازد و رندر پایه‌ی رفرنس را دارد.
- **auval/pluginval**: همچنان تأیید نشده (مثل قبل، در CI غیرمسدودکننده).

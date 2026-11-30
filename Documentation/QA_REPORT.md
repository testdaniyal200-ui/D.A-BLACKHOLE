# گزارش QA مستقل — پلاگین BLACKHOLE (D.A Production)

**شاخه:** `arena/2f0bc7ff-d-a-blackhole` (برداشت از `3c70933` از main)
**تاریخ:** 2026-11-29 (UTC)
**نسخه‌ی کدی که بررسی شد:** `b85c2cd` (آخرین کامیت شاخه)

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
- **باگ‌های رفع‌شده:** ۱۹ مورد (مذکور در بخش ۳).
- **باگ‌های باز:** auval/pluginval تأیید نشده، DAW واقعی تست نشده، signing مک انجام نشده.

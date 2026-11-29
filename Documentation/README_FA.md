# BLACKHOLE — راهنمای بیلد (فارسی)

**D.A Production — BLACKHOLE v1.0.0**  
افکت Spectral Gravity: کشیدن صدا به فضای تاریک، Pitch Dive، Spectral Freeze و جذب فرکانس‌ها.

## بیلد با GitHub Actions

1. فایل ZIP را Extract کن.
2. یک ریپازیتوری **خصوصی** GitHub بساز و تمام محتوا، مخصوصاً پوشه مخفی `.github` را در ریشه بگذار (`CMakeLists.txt` باید در ریشه باشد). بهتر است از GitHub Desktop استفاده کنی.
3. Push به `main`. وارد **Actions** شو، **Build BLACKHOLE** را انتخاب کن و در صورت نیاز **Run workflow** را بزن. JUCE 8.0.6 خودکار دانلود می‌شود؛ آن را کامیت نکن.
4. از **Artifacts** خروجی‌ها را بگیر: ویندوز VST3 و مک AU (کامپوننت) + VST3. هر دو لایه ZIP را باز کن. مک هم `auval` را اجرا می‌کند.

## نصب

- ویندوز: کل پوشه `BLACKHOLE.vst3` → `C:\Program Files\Common Files\VST3`
- مک: `BLACKHOLE.component` → `~/Library/Audio/Plug-Ins/Components`
- در DAW اسکن کن؛ کل پوشه پلاگین را منتقل کن، نه فقط فایل داخلش.

## کنترل‌ها

- **GRAVITY** — قدرت جاذبه طیفی (تیرگی و فرورفتن)
- **PITCH DIVE** — شیرجه پیچ تا ۱۲ نیم‌پرده
- **FREEZE** — یخ زدن طیف صدا
- **ABSORB** — جذب فرکانس‌های بالا
- **WIDTH** — پهنای استریویِ افکت
- **MIX** — ترکیب خشک/تر
- **OUTPUT** — سطح خروجی

ناب‌ها: کشیدن عمودی، اسکرول، دابل‌کلیک = ریست، شیفت = تنظیم ظریف.  
روی **اسم پریست** کلیک کن → منوی ۵۰ پریست در ۵ دسته. فلش‌ها قبلی/بعدی. ذخیره و بارگذاری پریست شخصی `.uwpreset`.

دکمه **LIVE/STILL** انیمیشن سیاه‌چاله واکنش‌گرا را روشن/خاموش می‌کند (روی صدا هیچ اثری ندارد).

## تست مستقل DSP

```
cmake -S . -B build-tests -DBH_DSP_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --parallel 2
ctest --test-dir build-tests --output-on-failure
```

نتایج در `TEST_REPORT.md`. کامپایل کامل JUCE و تست داخل DAW در محیط نویسنده انجام نشده است.

## عرضه تجاری

مجوز JUCE (AGPL/تجاری)، امضای دیجیتال و Notarization مک را قبل از انتشار بررسی کن. `RELEASE_CHECKLIST.md` را با ایجنت QA کامل کن.

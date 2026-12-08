# جراف برانش khawf/attack-foundation وخريطة علاقته بـ main

> الغرض: تسهيل الدمج على المسؤول عنه. هذا المستند خريطة فقط؛ لم يتم أي دمج.
> الرخصة لم تُلمس. فحص الخصوصية: لا اسم حقيقي ولا يوزرنيم ولا إيميل في هذا الملف أو ملفات الجراف المدفوعة.

## 1. لقطة التباعد (2026-12-08)

| العنصر | القيمة |
|---|---|
| الأساس المشترك (merge-base) | `51ba65f270` |
| هيد البرانش | `dc8bf2965c` — متقدم 8 كوميتات فوق الأساس |
| هيد main وقت الفحص | `25ca043a2a` — متقدم 60 كوميتًا فوق الأساس |
| ملفات غيّرها البرانش (نطاق الفحص) | 52 ملفًا |
| ملفات تغيرت في الطرفين (مرشحة تعارض) | **16 ملفًا** |

### كوميتات البرانش (8)
1. `7bd588516a` defense: the mirror keeps what it decides (QAR-H07)
2. `d018bc0e97` ir: first TX module with its detector in the same commit (C15 stays stub)
3. `67196e5296` plan: defense RSN truth before code
4. `69ce332813` defense: RSN facts reach the rules that judge them
5. `d1bdd9632` defense: branch review fixes for RSN, capture and baseline truth
6. `3f8342dc65` ir: branch review fixes for NEC timing, declaration and host parity
7. `990242a831` plan: defensive counterparts before code
8. `dc8bf2965c` defense: counterparts, vault, region caps, claim honesty

### محاور main منذ الأساس (60 كوميتًا، بالموضوع)
- **C01 سلسلة الثقة:** trust store وchain scan وoffer/replace، verifiers تقرأ store، first-use screen، signing key كملف، trusted key id/fingerprint وrefusal sentences.
- **Q397/Q400:** scroll لجسم التطبيق، task exit callback وcancel flag، real queue للمهام.
- **Console split:** فصل help/info لوحدة readonly مستقلة، console harness، checker يقرأ الوحدتين.
- **Gate/radio:** effect بلا target يرفض، acquisition يسمي effect وtarget والبوابة تقرر، passive observation بلا scope bit ومسجل ungated بسبب، empty set يفشل في كل gate.
- **Evidence/gates:** case id من ساعة الوقت، frame stamp، renderer يبنى كل test run، أمر واحد يشغل كل البوابات.
- **Q447 scrub:** إزالة اسم محمي من ملفين وبوابة تحتفظ بـ digest فقط، tokeniser، روابط docs.

## 2. الجراف الطازج للبرانش

بُني بـ graphify من سورس البرانش عند `dc8bf2965c` (components/qareen + main + host + tools؛ بلا LVGL/fonts/docs bulk):

- **2094 عقدة · 5681 علاقة · 116 مجتمعًا**
- الاستخراج: 77% EXTRACTED · 23% INFERRED · 0% AMBIGUOUS؛ لا import cycles.
- تحذيرات: 3 ملفات استخراج جزئي (hb_evidence.c، hb_gate_record.c، hb_widgets.c)، و55 ملفًا بلا رموز (أغلبها headers).
- التقرير الكامل: `docs/branch-graph/GRAPH_REPORT.md`؛ الـ manifest: `docs/branch-graph/manifest.json` (57KB).
- `graph.json` حجمه 2.38MB و`graph.html` ‏2.32MB — لم يُدفعا لحجمهما؛ يعاد توليدهما محليًا بـ `graphify extract <src> --code-only` ثم `graphify cluster-only <src>`.

### العقد المركزية (god nodes)
`main()` ‏74 علاقة، `hb_fonts()` و`run()` ‏43، `dump()` و`hb_ui_open_app()` ‏32، `hb_hex()` ‏28، `hb_effect_t` ‏26. وبالملفات: `hb_hal.h` ‏68، `hb_evidence.c` ‏52، `hb_detect.c` ‏46، `hb_gate.h` ‏44، `hb_console.c` ‏40، `hb_radio.c` ‏38، `hb_claims.h` ‏35.

### موديولات البرانش واتصالاتها
| الموديول | طبيعته | يتصل بـ | ملحوظة دمج |
|---|---|---|---|
| `hb_interference` | مصنّف passive نقي | CMake/Makefile + test_counterparts فقط | لا caller تطبيق بعد؛ دمجه إضافة ملفات |
| `hb_c2detect` | كشف passive نقي | CMake/Makefile + test_counterparts فقط | لا caller تطبيق بعد |
| `hb_vault` | خزنة مشفرة | CMake/Makefile + test_vault | يحتاج مفتاح C01 عند التكامل؛ fail-closed |
| `hb_region` | سياسة region/power | `hb_hal_wifi.c` يستشيره عند ضبط القناة | يلمس HAL مشتركًا |
| `hb_ir` + `hb_hal_ir` + `app_ir` | أول TX + detector | `hb_hal.h`، بوابة `hb_gate_check_desc`، app_ir | C15 STUB؛ لا بن ولا caller إرسال |
| مرآة الدفاع `hb_detect`/`hb_rsn`/`hb_baseline`/`app_defense` | hopping + probe + findings + baseline | console، claim، radio lease | قلب البرانش؛ app_defense تغير في الطرفين |
| `hb_gate_check_desc` | target داخل سجل التفويض | hb_gate.c/.h + hb_hal_ir | عقد بوابة يلمسه main أيضًا |

النمط العام: الموديولات الجديدة نقية ومعزولة عمدًا، فمعظم البرانش إضافات لا تعديلات. الخطر الحقيقي في العقود المشتركة: gate وradio وconsole وقوائم البناء.

## 3. خريطة التعارضات: 16 ملفًا في الطرفين

أُعيد التحقق ملفًا ملفًا (base/main/branch blob) ضد main الحالي، فالعدد ارتفع من 6 سابقًا إلى 16 مع حركة main.

| الملف | خطر | قصد البرانش | قصد main | إرشاد الحل الدلالي |
|---|---|---|---|---|
| `src/core/hb_console.c` | **عالي** | help/parser لأوامر detect findings/known صارمة | فصل help/info لوحدة readonly + harness | لا تدمج نصيًا؛ انقل أوامر detect لموضعها في بنية main الجديدة وحدّث checker |
| `src/core/hb_gate.c` + `hb_gate.h` | **عالي** | `hb_gate_check_desc` target في سجل التفويض | effect بلا target يرفض؛ scope يصف ما يحكمه | وحّد العقد: desc يجب أن يمر بقاعدة main الجديدة لا حولها |
| `interfaces/hb_radio.c` | عالي | capture lease liveness وقناة حقيقية | acquisition يسمي effect/target؛ passive ungated بسبب؛ one-releaser | راجع lease/kill/blind windows ضد قواعد main؛ اختبر test_radio من الطرفين |
| `src/apps/app_defense.c` | متوسط-عالي | hopping/baseline/findings/RSN | scroll Q397 وتعديلات عرض | خذ بنية main للعرض وأدخل منطق البرانش |
| `interfaces/hb_hal.h` | متوسط | إعلانات IR/capture/region | إعلانات radio/acquisition | دمج إعلانات؛ راجع تكرار/تعارض أسماء |
| `components/qareen/CMakeLists.txt` | متوسط | مصادر الموديولات الجديدة | مصادر console split وغيرها | اتحاد قوائم المصادر؛ لا تحذف أي طرف |
| `host/render/Makefile` | متوسط | مصادر host للموديولات والتستات | renderer/console split | اتحاد؛ تحقق host-excluded معه |
| `host/render/host-excluded.txt` | متوسط | استثناءات بسبب | استثناءات مسماة binary | كل استثناء يحتاج سببًا؛ لا استثناء صامت |
| `host/tests/callers-baseline.txt` | متوسط | callers جدد/مداخل IR | تقليص uncalled functions | أعد توليد/مراجعة؛ baseline لا يكبر بلا سبب |
| `host/tests/check_caps.py` | متوسط | مطابقة claim IDs دقيقة ورفض allowances فاسدة | empty set يفشل؛ counts من الصفوف | ادمج القاعدتين؛ دين البرانش صفر يجب أن يبقى صفرًا |
| `host/tests/check_console.py` | متوسط | تحقق subcommand نفسه | يقرأ وحدتي console | حدّثه لبنية main + أوامر detect |
| `host/tests/stub_hal.c` | متوسط | حذف hook غير مستخدم وتعديلات | حدود config stub ‏2048 | اتحاد؛ شغّل suite كاملة |
| `host/tests/test_console_gate.c` | متوسط | أوامر detect وبوابتها | console harness/gates | ادمج الحالات؛ لا تحذف تغطية |
| `host/tests/test_gate.c` | متوسط | desc/target binding | targetless refusal وscope semantics | الحالات يجب أن تثبت العقد الموحد |
| `host/tests/test_radio.c` | متوسط | lease liveness/kill | one-releaser/acquisition | حالات الطرفين معًا |

ملفات البرانش فقط (36): الموديولات الجديدة الخمسة وheadersها، hb_detect/hb_rsn/hb_baseline/hb_claim*، hb_hal_ir/wifi/host، app_ir، docs/CLAIMS.md وPLAN-DEFENSE-RSN.md، caps-unbacked.txt، وتستات counterparts/vault/ir/rsn/detect/baseline/evidence/log/scope/fuzz. هذه تدخل كما هي غالبًا.

## 4. عبّارات الاعتماد (dependency crossings)
- البرانش يعتمد على عقود main: بوابة gate (desc/target)، radio lease Q407، سجل claims وبوابة caps، سلسلة ثقة C01 (مفتاح vault)، بنية console بعد الفصل.
- main لا يعتمد على البرانش؛ الدمج اتجاهه إدخال قدرات البرانش في عقود main الأحدث، لا العكس.
- أخطر تقاطع دلالي: قاعدة main «effect بلا target يرفض» مع `hb_gate_check_desc`، وقاعدة «passive ungated بسبب» مع capture الدفاع، وone-releaser مع lease liveness.

## 5. قائمة دمج مقترحة للمسؤول عنه
1. جمّد لقطة: سجّل هيدي الطرفين قبل الدمج؛ main يتحرك بسرعة.
2. ادمج main داخل البرانش أولًا (أو rebase بقرار المسؤول) وحل الـ16 ملفًا بالترتيب: gate ثم radio ثم console ثم app_defense ثم قوائم البناء ثم checkers/tests.
3. وحّد عقد gate واختبر test_gate + test_radio + test_console_gate قبل أي شيء آخر.
4. مصالحة سجل claims: البرانش صفّى الدين 17 ← 0 (7 BUILT مسماة بتستات، 10 نزلت STUB بعائق مسجل)؛ تأكد أن سجل main بعد الدمج لا يعيد BUILT غير مسماة ولا يرفع سقف caps-unbacked عن صفر.
5. أعد تشغيل بوابات host الكاملة: test_detect/rsn/ir/vault/counterparts/baseline/gate/radio/console، fuzz_rsn، check_caps/console/srcset/callers، وأمر main الموحد لكل البوابات.
6. فحص خصوصية الشجرة المدمجة كاملة قبل الدمج النهائي.
7. **قرار معلّق لصاحب المشروع:** اسم موروث من الأساس في `host/tests/test_token.c` (سطران) لم تُدخله كوميتات البرانش؛ يُستبدل باسم اختبار محايد أم يبقى؟ لم يُلمس في هذا العمل.
8. بعد الدمج: ESP-IDF build وإثبات هاردوير/لاب قبل ترقية أي STUB؛ ربط مفتاح vault بسلسلة C01؛ caller تطبيق لموديولات interference/c2detect أو بقاؤها منطقًا مختبرًا بلا ادعاء أكبر.
9. الرخصة مؤجلة لآخر الشغل بقرار صاحب المشروع؛ لم تُلمس.

## ملحق: ملخص جاهز للبرانش
برانش `khawf/attack-foundation` عند `dc8bf2965c`، 8 كوميتات فوق `51ba65f270`: مرآة دفاعية (hopping/probe/findings/baseline/RSN)، IR أول TX مع detector وبوابة target-bound (C15 STUB)، كشف تداخل وC2 passive، خزنة مشفرة fail-closed، سياسة region/power، وتصفية دين ادعاءات 17 ← 0. الجراف: 2094 عقدة و5681 علاقة و116 مجتمعًا. التباعد عن main ‏60 كوميتًا و16 ملفًا مشترك التغيير، أخطرها hb_console.c وعقد gate وradio. الدمج يحتاج توحيد عقود gate/radio/console وإعادة بوابات host كاملة؛ لا إثبات هاردوير بعد.

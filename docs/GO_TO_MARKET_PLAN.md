# From working prototype to selling it (for a software engineer new to hardware)

**Updated 4 December 2026.** The first version (16 Nov) assumed a battery plus bike power and an IMU. Since then the
product, the cost model and most of the software have been decided or built. This version describes the product as
decided and says honestly what is done, what is only planned, and what is unproven.

Companion docs: `HARDWARE_DESIGN_SPEC.md` (the decided hardware, for professor review), `POWER_DESIGN_USBC.md`,
`hardware/cost_model_final_product.xlsx` (cost), `LEARN_PCB_DESIGN.md` and `KICAD_LESSON_1.md` (you design the board),
`PRODUCT_SPEC.md` (spec draft, rider interviews). `HARDWARE_ROADMAP.md` and `HARDWARE_PCB_GUIDE.md` are older research
and still describe the superseded battery design: use them for background only.

Items marked **(verify)** are from general knowledge or vendor/search summaries: confirm with an official source, a
CA/lawyer or a compliance consultant before spending money. Items marked **(assumption)** are inputs to the cost model,
not quotes.

---

## 0. The product as decided, and where you are

| Decision | Value |
|---|---|
| Display | Round **1.45" IPS TFT, 412 × 412, QSPI, 800+ nit, optically bonded** with anti-reflective cover glass. Panel not yet chosen or quoted |
| Power | **From the bike through a USB-C lead** into the rider's own 12 V USB charger. **No battery**, no charger chip, no IMU, no hardwired cable |
| Chip | **ESP32-S3-MINI-1 module** (pre-certified radio, antenna and flash on the module) |
| Link | Bluetooth LE to the phone. The phone navigates; the device only displays |
| Screen | Layout B: big arrow and distance when a turn is within 300 m; otherwise arrow, distance, street, north-up route mini-map, distance left and minutes left. Status screens: rerouting, arrived, choose a destination, waiting for phone |
| Case | Waterproof (target IP67), two-part plastic housing with bonded glass front and a handlebar clamp |
| Design | You design the board and case with this assistant's help; professors review at the gates in `HARDWARE_DESIGN_SPEC.md` §8 |
| Cost goal | Below ₹5,000 all-in production cost, to sell at ₹6,000 (see §5: this only works at about 2,000+ units) |
| First batch | **100 devices, no moulds** (machined or printed cases, hand assembly) |

### Status by area

| Area | Done | Not done or unproven |
|---|---|---|
| **Phone app** (Android, Google Navigation SDK) | Share a place from Google Maps, turn-by-turn feed, Bluetooth to the ESP32: **verified on a real phone**. Route-line and position feed: built, 117 unit tests | Route-line feed **never tried with the device**. Locked-screen reliability on long rides and other phone brands untested. Arrival and idle screens coded, not checked on the phone |
| **Bluetooth protocol** | v1 plus the map feed (`NavRoute`, `NavPos`), same example bytes asserted by Kotlin and C++ tests | Nothing known |
| **Prototype hardware** | ESP32 DevKit + 0.96" OLED: **works on real hardware** | The OLED cannot draw the map |
| **Display simulator** (`tools/minimap_sim`) | 412 × 412 simulation of both layouts from real Bluetooth bytes; legibility numbers; sunlight preview; 41 tests | Sunlight model and panel dimensions are assumptions |
| **Product firmware** (`firmware/product-esp32s3`) | Layout B renderer: matches the simulator on a PC; **builds for the ESP32-S3**; tested with about 30,000 random screens | **Never run on a chip.** **Panel driver missing** (needs the controller's datasheet). Render time on the chip is an estimate (60–100 ms). No brightness control, no button handling |
| **Hardware design** | Parts list `bom_v2.csv`, pin budget, power design, spec for review, cost model | No schematic, no PCB, no case drawing yet. Panel unquoted. Draft pin plan not checked against the final panel |
| **Cost model** | Per-unit cost at 500 / 2,000 / 10,000 units and for the first 100 | Prices are assumptions until quotes arrive (§5) |
| **Demand** | Rider-interview kit and landing-page copy are written (`PRODUCT_SPEC.md`) | No evidence in the repository that interviews or pre-orders have started |
| **Compliance, company, funding** | Researched and listed (§4, §6) | Not started |

**In hardware terms you are between the prototype and EVT** (the first custom board): the phone-to-device link is
proven on the bench, the screen is designed and its code exists, and the next unknowns are the panel, the USB-C
connector on a real bike, and whether anyone will pay the price the costs require.

---

## 1. The mental model: hardware releases work like software releases, but you can't hot-fix

| Software | Hardware equivalent | What it means |
|----------|--------------------|---------------|
| Proof of concept | **Prototype** (done: phone app + ESP32 + OLED) | Works on a bench |
| Alpha | **EVT** (engineering validation) | First custom PCB, 5–10 units; does it work at all? **(next)** |
| Beta | **DVT** (design validation) | Near-final design; rugged, waterproof, environmental tests, 30–50 units to real riders |
| Release candidate | **PVT** (production validation) | Made on the real production line, 100–500 units; test the *process* |
| GA | **MP** (mass production) | Repeat orders |
| Dependency list | **BOM** | Every part, supplier, price, lead time (`bom_v2.csv`) |
| Build artifacts | **Gerber + assembly files** | What the factory builds from |
| CI tests | **Factory test jig** | Every unit is tested before packing |
| Deploy | **OTA update** | The only part you *can* fix after shipping |

**Big difference:** a bug in a mould or a PCB costs weeks and money, and shipped devices can't be patched except by
firmware. So you validate *before* spending on tooling and inventory. That is why the first batch is 100 units with no
moulds.

---

## 2. Step by step

### Step 0: Decide it's worth building (2–4 weeks, almost no cost) **(not started as far as the repository shows)**
- Talk to **20+ riders**: do they want this, and at what price? What do they use today (phone mount, Beeline)? Use
  the interview kit in `PRODUCT_SPEC.md`.
- Put up a **landing page and take refundable pre-orders / a waitlist** (own website with an Indian payment gateway).
- Buy and study a **Beeline Moto II** (and one more device): price, weight, size, app, reviews, complaints.
- **Test two prices, not one.** The cost model says ₹6,000 loses money below about 2,000 lifetime units (§5), so ask
  riders about ₹6,000 *and* about ₹9,999, and note which riders already have a 12 V USB socket on the bike.
- **Gate:** enough serious pre-order interest at a price that covers your costs. If not, stop or change the product.

### Step 1: Lock the product spec (2–4 weeks)
Most of this is decided (§0). Still open: the **business model** (one-time price, or price plus a subscription to cover
the per-ride Google cost: India about $0.008 per destination after 7,000 free per month **(verify)**), what is in the
box (USB-C lead, mount), and the supported bikes (check the 22 mm handlebar / mirror-stem assumption).

### Step 2: Prove the risky unknowns (4–6 weeks, run in parallel)
| Unknown | How | Status |
|---|---|---|
| **The panel**: price, minimum order, controller IC, brightness, bonding, temperature rating (-20 to +70 °C) | Ask 3 panel makers for quotes and the datasheet; order samples | **Blocks the driver and the real cost** |
| **Map feed on a phone with the device** | Run the app on your phone against the ESP32 and watch both logs for the route and position messages | Not done |
| **Screen speed on the chip** | Run `firmware/product-esp32s3` on any ESP32-S3 dev board; it prints frame times over serial | Not done |
| **USB-C connector on a vibrating, wet handlebar** | Test three connector types on a real bike for a week and in rain | Not done; the first thing to prove in `POWER_DESIGN_USBC.md` |
| **Bike charger behaviour** | Log voltage on the target bikes: engine off, cranking, idle, revving, lights; try several charger brands | Not done |
| **Sunlight readability** | Real panel in real sun; the simulator's model is only a guide | Needs the panel |
| **Locked-screen reliability** | The app on 3+ phone brands, screen locked, for a long ride | Not done |

Result: panel and connector decisions and a BOM with real quotes.

### Step 3: Build the team and partners (start in Step 0)
You design the board and case yourself with this assistant, reviewed by your professors. You still need access to:
- a **second pair of eyes on the PCB**: your professors at the review gates, ideally one outside review before the first
  order,
- a **mechanical/industrial designer or a CNC/print service** for the case, gaskets and mount,
- a **compliance consultant** (WPC, labelling, test lab),
- a **manufacturing partner**: an online PCB-assembly service for the first 100; an EMS and a mould maker only later.
Hardware incubators near you (Maker Village, Kochi, a Kerala hardware incubator **(verify)**; Kerala Startup Mission
prototyping access and grants **(verify)**) can lend equipment and introductions.

### Step 4: EVT, the first custom board (2–3 months)
Own PCB, about 45 mm round, 4 layers: ESP32-S3-MINI-1, panel FPC connector, **USB-C input with ESD, surge and
over-voltage protection**, 5 V to 3.3 V buck, backlight boost driver, ambient light sensor, four buttons. **No battery,
charger, fuel gauge, IMU or pogo pins.** Printed case. Order 5–10 boards after a professor review.
**Gate:** one unit runs a full day on a bike, survives engine-start resets and boots to a useful screen in a few seconds.

### Step 5: DVT, a rugged, near-final design (2–3 months)
Real case and gasket (machined or cast, not injection tooling yet), IP67 and vibration tests at a lab, firmware hardened
(see §3). 30–50 units to beta riders. **Gate:** passes environmental tests; riders keep using it.
*The first batch of 100 can double as the DVT/PVT build if the design is stable enough: decide at the end of EVT.*

### Step 6: Compliance, in parallel with DVT (do not leave it to the end)
| Item | Notes |
|------|-------|
| **WPC ETA** (radio) | Required to sell wireless devices in de-licensed bands; **self-declaration** on the Saral Sanchar portal (DoT). The cost model uses ₹10,000 per model **(verify)** |
| **Bluetooth SIG listing** | Needed to use the Bluetooth brand; about US$11,000–12,000 for an Adopter, about ₹1.05 lakh in the model; a pre-certified module helps **(verify)** |
| **Vibration / IP67 / EMC tests** | Accredited lab (IEC 60068-2-64 vibration; IEC 60529 ingress). The model assumes ₹2 lakh for a first batch **(assumption: ask a consultant)** |
| **Battery rules** | **No longer apply**: with no battery there is no BIS battery registration and no UN38.3 shipping test. Removing the battery was part of the reason for the power decision |
| **E-waste producer obligations** | India has e-waste rules with producer registration; whether they apply to this product is **not settled (verify)** |
| **Legal Metrology labelling** | Packaged goods must show manufacturer/importer name and address, MRP incl. taxes, date of manufacture/import, consumer-care contact, country of origin; a QR code is allowed for some of it on electronics **(verify)** |
| **Vehicle rules** | The device is powered through the rider's own USB charger, so the vehicle-electrical part is the charger maker's. Whether an aftermarket accessory needs AIS-004 approval is **unconfirmed (verify)** |
| **Fonts and open source** | The firmware font data comes from Liberation Sans Bold under the SIL Open Font License: keep the licence text with the product (`firmware/product-esp32s3/lib/mnui/OFL.txt`). Check the licences of NimBLE and other libraries before sale |
| **Google terms** | Confirm Navigation SDK guidance may be shown on your hardware in a *product* |

### Step 7: PVT, pilot production (2–3 months)
Pick the manufacturer, freeze the BOM, order parts (**long lead times are common, plan for weeks to months (verify)**),
build a **factory test jig**, make 100–500 units, run quality checks, do real packaging.
**Gate:** defect and yield targets met; first units survive shipping.

### Step 8: Launch and sell
- Channels: your own website, Amazon India / Flipkart, motorcycle accessory dealers and clubs. Pre-orders first.
  (Marketplaces and dealers take a larger cut, so the MRP in §5 would need to be higher.)
- App on the **Play Store** (one-time fee about $25); iOS later (Apple's developer programme is yearly).
- **Warranty, returns and support**: a defined warranty period, replacement process, a support email/WhatsApp, a FAQ.
- Ship fixes by **OTA**; keep a **spare stock** for returns.

---

## 3. Production-readiness for the software side

**Device firmware**
- **Done on a PC, not on a chip:** the screen renderer, with tests and fuzzing. **Missing:** the panel driver, brightness
  control from the light sensor, button handling, a board definition for the real PCB.
- **Power behaviour:** the device reboots at every engine start. Needs a fast boot to "Waiting for phone", automatic
  Bluetooth reconnect, brownout handling. No charging, fuel gauge or sleep logic is needed.
- OTA updates with signed images and rollback; secure boot and flash encryption (irreversible: plan it carefully).
- Proper Bluetooth security/bonding, device identity, factory-test mode, serial-number provisioning, crash/log counters.
- Reconnect robustness (the pairing issue with Android's system pairing becomes a **support** issue at scale).
- Known display gaps: if no data arrives for 5 s the screen shows "Waiting for phone" even while connected; the
  "Off route" screen was removed because Google's SDK goes straight to rerouting; speed is sent but not drawn.

**Android app**
- Release build, signing, ProGuard/R8, crash reporting, analytics with consent.
- **Play Store declarations:** background location and foreground-service use need justification; a privacy policy and
  the Data Safety form **(verify)**.
- Location history is sensitive personal data: India's Digital Personal Data Protection Act applies **(verify current
  status/rules)**.
- Cost controls: Google quota and budget alerts, per-ride cost monitoring. A **plan B routing engine** exists in code
  (the route follower, 57 tests) but is not connected to the app and was never run against live Ola Maps or Mappls data.
- Street names: non-Latin names (Kannada, Hindi) are dropped and long names are cut to 20 characters. Decide whether to
  transliterate and to abbreviate ("Road" to "Rd") on the phone.
- Arrival clock time ("arrive 7:42 PM") is not supported: the device has no clock and the protocol has no field for it.
- Support tools: in-app "send diagnostics", firmware update screen, clear Bluetooth help.

---

## 4. Business set-up checklist (India) **(verify with a CA/lawyer)**
- Company registration (Pvt Ltd/LLP), PAN, current bank account, **GST registration** (the cost model uses 18 % on the
  finished device: sources differ, confirm the HSN code and rate).
- **Udyam (MSME)** registration; **DPIIT Startup India** recognition if eligible.
- **IEC** (import-export code) if you import components or finished goods.
- **Trademark** the name/logo; consider design registration for the enclosure.
- Contracts with the manufacturer: ownership of design files and tooling, quality terms, IP protection.

---

## 5. The money (from `hardware/cost_model_final_product.xlsx`: assumptions, not quotes)

Assumptions: ₹90 per US$, panel US$10 plus bonding and cover glass US$3 at about 1,000 pcs (mid case), 5 % after-sales
reserve, 40 % target margin on the ex-GST price, own-website sales (2.5 % payment fee, ₹90 shipping), 18 % GST.

### Per unit, by lifetime volume (rupees)
| Lifetime units | 500 (pilot) | 2,000 (launch) | 10,000 (scale) |
|---|---|---|---|
| Factory cost per unit | 3,919 | 3,510 | 3,105 |
| One-time costs spread over the units | 4,900 | 1,225 | 245 |
| **All-in production cost** | **8,819** | **4,735** | **3,350** |
| Under your ₹5,000 ceiling? | no | **yes** (₹265 to spare) | yes |
| Profit per unit at **MRP ₹6,000** | −4,147 | −43 | +1,363 |
| MRP for the 40 % margin, own website | 18,700 | 10,300 | 7,400 |
| MRP if the one-time costs are funded separately as R&D | 8,700 | 7,800 | 6,900 |

One-time costs total about ₹24.5 lakh with moulds (design, tooling about ₹10 lakh, certification, prototypes, test jig).
With the panel at its low or high price case the all-in cost at 2,000 units is ₹4,370 or ₹5,329.

**What this means:** ₹6,000 only breaks even at about 2,000 lifetime units. At 10,000 units it earns about ₹1,360 per
unit (a 27 % margin, still below the 40 % target). Selling about 500 units at ₹6,000 loses about ₹4,100 on each. Either find the volume, or price higher at launch
(around ₹9,999 earns a profit at 2,000 units in the model), or cut cost (the panel and bonding are the largest items).

### The first 100 devices (no moulds, hand-assembled)
- **Factory cost about ₹7,332 per device** (parts ~₹6,622, duty ~₹361, scrap 5 %); the panel and bonding alone are
  about ₹1,800 of that and are **unquoted** (the model used sample-level prices).
- **One-time costs about ₹11.95 lakh** (electronics design ₹3.5 lakh, mechanical design ₹2.5 lakh, prototypes ₹2.5 lakh,
  radio approval ₹10,000, Bluetooth listing ₹1.05 lakh, lab tests ₹2 lakh, test fixture ₹30,000), i.e. ₹11,950 per
  device if spread over 100. Most of the design cost is smaller if you do more of the design yourself.
- So the first 100 cannot be sold at ₹6,000. Treat them as **funded pilot units** for early adopters and beta riders,
  priced near cost or given to testers, and use them to prove the product before ordering moulds.
- Not in the model: marketing, app development, company set-up, working capital.

### Funding options
Pre-orders, savings, a small seed round, grants/incubator support, customer-funded pilot batch.

---

## 6. Biggest risks and how to cut them
| Risk | What to do |
|------|------------|
| Nobody wants it at the price the costs require | Step 0: pre-orders at ₹9,999 *and* ₹6,000 before spending on the board |
| **USB-C connector fails on a wet, vibrating handlebar** | Test three connector types on a real bike first; locking, sealed, strain-relieved |
| **Panel price, minimum order or sunlight readability worse than assumed** | Get quotes and samples now; require optical bonding and anti-reflective glass; test in real sun. The panel is rated only -20 to +70 °C and a sun-baked handlebar can exceed that |
| Panel controller needs a driver you cannot write from the datasheet | Choose a panel whose controller has a published driver or reference code |
| Riders without a 12 V USB socket, or a poor charger | Ask in the interviews; publish a tested-charger list; consider selling one |
| Device reboots at every engine start | Fast boot, auto reconnect; a supercapacitor if riders mind |
| Locked-screen / background Bluetooth unreliable on many phones | Test on 3+ brands before DVT |
| Waterproofing/vibration failures late | Test at DVT, not PVT |
| Certification or labelling surprises | Start compliance at DVT; ask a consultant about AIS-004 and e-waste |
| Google terms or cost at scale | Confirm early; keep plan B routing |
| Cash tied up in inventory | Small first batch; pre-orders |
| Single supplier/part shortage | Second-source plan, pre-certified modules |
| Firmware cloned | Secure boot and flash encryption in production |

---

## 7. Next 30 days: concrete actions, in order
1. **Choose the panel.** Ask three makers for a 1.45" round 412 × 412 800-nit optically bonded panel: price at 100 and 1,000,
   minimum order, controller IC, datasheet, temperature rating, FPC pinout. This unblocks the panel driver and the real cost.
2. **Run the app against the ESP32 prototype** and check the route-line messages arrive (`firmware/prototype-esp32`
   prints them on serial; the app log says "Map feed supported" and "Map feed: route of N points").
3. **Run `firmware/product-esp32s3` on any ESP32-S3 dev board** and note the frame times it prints.
4. **Start the demand test:** 20 rider interviews, a landing page with a waitlist, pre-orders at two prices.
5. **Bench power tests** from `POWER_DESIGN_USBC.md`: log a charger on your bike through engine start; try three
   USB-C lead types in rain and vibration.
6. **Continue the KiCad lessons** and send the USB-C to 3.3 V schematic to your professors for the first review gate.
7. Buy a **Beeline Moto II** for comparison and teardown.
8. First call with a **compliance consultant** (WPC ETA, Legal Metrology, whether AIS-004 or e-waste rules apply) and with
   **2–3 PCB-assembly services** (minimum order, lead time, testing).
9. Decide the **company structure** with a CA and how the ₹11.95 lakh first batch is funded.
10. Run the **locked-screen test** on three phone brands.

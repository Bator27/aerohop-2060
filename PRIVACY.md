# Privacy Policy — AeroHop 2060

**Effective date:** 26 December 2026
**Developer:** Zádori-Fekete Dávid
**Repository:** https://github.com/Bator27/aerohop-2060

AeroHop 2060 is a free, open-source, fully offline 2D game.

## 1. Data Collection

AeroHop 2060 collects, transmits, shares, and sells **zero personal data**. The game:

- Makes no network requests.
- Has no user accounts or sign-in systems.
- Includes no analytics, telemetry, crash reporting, or advertising SDKs.
- Includes no real-money in-app purchases or payment processing.
- Does not use tracking cookies.

## 2. Local Storage (`save.dat`)

All progress and preferences are stored solely on your own device in a plain-text file named `save.dat`. It stores:

- In-game currency and best score.
- Purchased upgrades, consumables, and auto-buy toggle preferences.
- Audio mute settings (`music_muted`, `sfx_muted`).
- The age value entered on the first-launch age prompt.

None of this data ever leaves your device or is sent to the developer or any third party.

## 3. Deleting Local Data

You can erase all locally stored data at any time in two ways:

1. In the game, open **SETTINGS**, select **DELETE LOCAL SAVE**, and confirm the two-step prompt.
2. Delete the `save.dat` file directly from the game directory.

## 4. Children's Privacy

Because AeroHop 2060 operates completely offline and never collects or transmits data, no personal information is collected from players of any age, including children under 13 or 16. The first-launch age prompt stores a local number in `save.dat` only.

## 5. Web Builds and Cookies

Desktop builds do not use cookies. If someone compiles the optional WebAssembly target (`make web`) and hosts it on a web server, AeroHop 2060 itself does not set tracking cookies or run analytics. Standard web server access logs or browser storage behaviour are controlled solely by the operator of that server and the user's browser.

## 6. In-Game Prize Wheelspin

The end-of-run chest wheelspin uses free, in-game earned currency and run duration only. It involves no real money, paid loot boxes, or gambling.

## 7. Third-Party Libraries

AeroHop 2060 links against open-source libraries listed in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) (`raylib`, `GLFW`, and `miniaudio`). None of these libraries include telemetry or tracking features in this project.

## 8. Contact

For questions or privacy enquiries, open an issue on GitHub:
https://github.com/Bator27/aerohop-2060/issues

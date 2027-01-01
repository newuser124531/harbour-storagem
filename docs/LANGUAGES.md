# Language coverage

Choose an interface language in **Settings → Preferences → Language**. Newuser Storage M ships the same 47 languages as AtlasFish and DeejayFish. English uses British English, and Portuguese uses European Portuguese. Simplified Chinese, Traditional Chinese, Hong Kong Chinese, and Cantonese have separate catalogues. [Language list](../translations/languages.json)

All messages extracted from Newuser Storage M’s QML and C++ sources are included in each catalogue. Sailfish security prompts, system controls, filenames, and service-provided content can use the system language or the source text.

Run `python3 tools/check-translations.py --require-all` from the repository root with Qt Linguist installed. Report mistranslations with the selected language and the screen where the text appears. [Contributing](../CONTRIBUTING.md)

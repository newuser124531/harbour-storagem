# Language coverage

Open **Settings → Language** to choose an interface language. The build includes 47 Qt translation catalogues, including English and separate variants for Simplified Chinese, Traditional Chinese and Hong Kong Chinese. The app’s language list records each supported language. [Language list](../translations/languages.json)

To check coverage and placeholders, run `python3 tools/check-translations.py --require-all` from the repository root with Qt Linguist installed. Report mistranslations with the selected language and the screen where the text appears. [Contributing](../CONTRIBUTING.md)

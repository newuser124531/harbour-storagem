# Language coverage

Choose an interface language in **Settings → Language**. Newuser Storage M ships the same 47 languages as AtlasFish and DeejayFish. English uses British English, and Portuguese uses European Portuguese. Simplified Chinese, Traditional Chinese, Hong Kong Chinese, and Cantonese have separate catalogues. [Language list](../translations/languages.json)

All messages extracted from Newuser Storage M’s QML and C++ sources are included in each catalogue. Sailfish security prompts, system controls, filenames, and service-provided content can use the system language or the source text.

Run `python3 tools/check-translations.py --require-all` from the repository root with Qt Linguist installed. Report mistranslations with the selected language and the screen where the text appears. [Contributing](../CONTRIBUTING.md)

Check the translated strings in their screen context. Use short, direct labels for buttons and tabs. Keep details in the surrounding text or accessible descriptions when the action is already clear. Use consistent terms across related controls, and retain the steps and outcomes in recovery messages. Check controls on a narrow screen at the largest text setting. The catalogue checker catches selected English fallbacks and identical labels for distinct actions.

Keep the app name and input examples such as `YYYY-MM-DDThh:mm:ssZ` and `*.tmp, cache, thumbs-*` unchanged. Check shared labels in their screens so that search, file actions, playback, and account terminology keep the same meaning across the app. In European Portuguese, the search action uses **Pesquisar** and the settings section uses **Aspecto**.

For European Portuguese, use **Carregar** to upload, **Descarregar** to save a file outside the app, and **Guardar na aplicação** to keep an encrypted local copy. **No dispositivo** is the short label for the area that lists those copies. MEGA’s public product descriptions can help align common service terms. [MEGA product description](https://apps.apple.com/app/mega/id706857885)

# NexusPC localization plan (RU / EN)

## Website

The website has a RU/EN switch in the top bar. The selection is persisted in browser `localStorage`; Russian is the default. The archive catalog also localizes dynamic labels, dates, filters, empty states and download/source actions.

## Windows and Linux applications — planned

Add a language selector to Settings in both implementations. The selected language should be saved in the user configuration and restored after restart.

Localization scope:

- all window, page, button, dialog, tooltip and error labels;
- notifications, status messages and system confirmations;
- Telegram bot replies and inline menus;
- locale-aware dates, numbers and units.

Do not translate technical identifiers, API commands, filenames, paths, logs or diagnostic codes. Those must remain stable across languages.

## Implementation approach

Windows and Linux are independent C++ implementations, so they need separate localization adapters but should share terminology. Preferred resources are `ru.json` and `en.json` (or equivalent embedded resources), with stable keys such as `settings.language`, `status.online` and `telegram.help`. Avoid positional string IDs and partial-text substitution.

The first localization release should provide:

1. RU and EN in Settings, persisted selection and restoration on launch.
2. Consistent translations for GUI and Telegram replies.
3. Long-string, wrapping, DPI and Qt6 scaling checks.
4. Tests for dictionary key parity and missing translations.
5. Assurance that language changes do not alter commands, config formats, logs or protocol behavior.

Status: **planned**. This feature is not implemented in Windows 1.6.1 or Linux 0.5.0.

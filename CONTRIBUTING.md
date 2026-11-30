# Contributing to NexusPC

Thanks for your interest. NexusPC contains separate Windows and Linux implementations; changes should target the correct platform directory.

## Before opening an issue or pull request

1. Search existing issues and the validation reports.
2. State the affected platform and exact source snapshot.
3. Include reproduction steps and expected/actual behavior.
4. Remove Telegram tokens, Telegram user IDs, personal paths, screenshots with private data, and local configuration files.

## Pull requests

- Keep changes focused and explain why they are needed.
- Do not silently merge the Claude experimental branch into ZCode.
- Update the platform-specific CHANGELOG and relevant documentation.
- Add or update tests where practical.
- Run the repository validation scripts:

```powershell
python scripts/build_website.py --check
python scripts/validate_repository.py
```

- Do not describe a change as tested on Windows/Linux unless it was actually built and run on that platform.
- Never commit `config.json`, `.env`, bot tokens, private keys, local build directories, or real diagnostic logs.

## Security-sensitive changes

Do not put exploit details or credentials in a public issue. Follow [`SECURITY.md`](SECURITY.md).

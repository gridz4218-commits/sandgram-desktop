# Безопасность

## Какие версии поддерживаются

Исправления выходят только в [последней версии](https://github.com/sandgram-official/sandgram-desktop/releases/latest). Если у вас старая, сначала обновитесь.

## Как сообщить об уязвимости

Не пишите о ней в Issues: их видят все. Напишите в Telegram [@alacud](https://t.me/alacud):

- версию Sandgram и Windows;
- что может сделать злоумышленник;
- как это повторить.

Не присылайте пароли, коды входа и папку `tdata`: по ней можно войти в ваш аккаунт.

После исправления мы расскажем об уязвимости в описании версии. Если хотите, укажем ваше имя.

## Откуда скачивать

Только со страницы [Releases](https://github.com/sandgram-official/sandgram-desktop/releases). В описании каждой версии есть SHA-256 архива. Проверить его можно в PowerShell:

```powershell
Get-FileHash .\Sandgram-Windows-v0.16.zip
```

Если ошибка есть и в обычном Telegram Desktop, [сообщите и самому Telegram](https://telegram.org/faq#security).

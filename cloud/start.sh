#!/bin/bash
set -euo pipefail
cd "$HOME/.local/lib/androliz"
export ANDROLIZ_WEB_ORIGIN="${1:?Нужен HTTPS-адрес без завершающего слеша}"
export ANDROLIZ_WEB_KEY_FILE="$PWD/access.key"
exec ./androliz --web

#!/bin/bash
# Переносимый Linux-бандл: twi-scanner + необходимые разделяемые библиотеки.
# Требует установленной LibFT4222 на машине сборки (не mock). См. README.

set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$PROJECT_DIR/build-deploy"
DEPLOY_DIR="$PROJECT_DIR/deploy/dist"
APP_NAME="twi-scanner"

echo "=== Deploy $APP_NAME (CLI, Release + LibFT4222) ==="

cmake -S "$PROJECT_DIR" -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DTWI_REQUIRE_FT4222=ON \
    -DBUILD_TESTING=OFF
cmake --build "$BUILD_DIR" -j"$(nproc)"

BIN="$BUILD_DIR/$APP_NAME"
if [[ ! -f "$BIN" ]]; then
    echo "ERROR: $BIN not found" >&2
    exit 1
fi

rm -rf "$DEPLOY_DIR"
mkdir -p "$DEPLOY_DIR/bin" "$DEPLOY_DIR/lib"

install -m 755 "$BIN" "$DEPLOY_DIR/bin/$APP_NAME"

# Библиотеки, которые нельзя копировать в бандл: загрузчик и glibc должны быть
# системными. Их подмена ломает запуск на целевой машине с другой версией glibc.
is_system_library() {
    case "$(basename "$1")" in
        ld-linux*|ld64*|libc.so.*|libm.so.*|libdl.so.*|librt.so.*|\
        libpthread.so.*|libgcc_s.so.*|libstdc++.so.*|libresolv.so.*)
            return 0
            ;;
        *)
            return 1
            ;;
    esac
}

copied=0
while read -r lib; do
    [[ -f "$lib" ]] || continue
    if is_system_library "$lib"; then
        echo "  skip (system): $(basename "$lib")"
        continue
    fi
    cp -L -n "$lib" "$DEPLOY_DIR/lib/"
    echo "  bundle: $(basename "$lib")"
    copied=$((copied + 1))
done < <(ldd "$BIN" | awk '/=> \// {print $3}')

# libft4222 может подгружаться динамически, поэтому её берём и напрямую
for libpath in /usr/local/lib/libft4222.so* /usr/lib/*/libft4222.so*; do
    [[ -e "$libpath" ]] || continue
    cp -L -n "$libpath" "$DEPLOY_DIR/lib/" 2>/dev/null || true
done

if [[ ! -e "$DEPLOY_DIR/lib/libft4222.so" ]] && ! ls "$DEPLOY_DIR"/lib/libft4222.so* >/dev/null 2>&1; then
    echo "ERROR: libft4222 was not bundled; the binary would not run on the target" >&2
    exit 1
fi

echo "  bundled $copied dependency library file(s) plus libft4222"

cat > "$DEPLOY_DIR/run.sh" << 'EOF'
#!/bin/bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
export LD_LIBRARY_PATH="$SCRIPT_DIR/lib:${LD_LIBRARY_PATH:-}"
exec "$SCRIPT_DIR/bin/twi-scanner" "$@"
EOF
chmod +x "$DEPLOY_DIR/run.sh"

cat > "$DEPLOY_DIR/README.txt" << 'EOF'
twi-scanner — portable Linux bundle

Run:
    ./run.sh --help
    ./run.sh -c devices

The FT4222 device needs read/write access. Without a udev rule you may have to
run as root; see the project README for the recommended rule.
EOF

ARCHIVE="$PROJECT_DIR/deploy/${APP_NAME}-portable-$(date +%Y%m%d).tar.gz"
tar -czf "$ARCHIVE" -C "$PROJECT_DIR/deploy" dist

echo "Bundle : $DEPLOY_DIR"
echo "Archive: $ARCHIVE"
echo "Run    : cd $DEPLOY_DIR && ./run.sh --help"

#!/usr/bin/env bash
# install.sh — build AURA and install it globally for VS Code
#
# Run once after cloning:  bash install.sh
# Run again after any code change to pick up the new binary.

set -e
REPO="$(cd "$(dirname "$0")" && pwd)"

echo "==> Building AURA compiler..."
cmake -S "$REPO" -B "$REPO/build" -DCMAKE_BUILD_TYPE=Release -DENABLE_TESTS=OFF > /dev/null
cmake --build "$REPO/build" --target aura

echo "==> Installing binary to ~/.local/bin/aura..."
mkdir -p "$HOME/.local/bin"
cp "$REPO/build/aura" "$HOME/.local/bin/aura"

# Add ~/.local/bin to PATH in both common shells if not already there
for RC in "$HOME/.zshrc" "$HOME/.bashrc"; do
    if [ -f "$RC" ] && ! grep -q '\.local/bin' "$RC"; then
        echo 'export PATH="$HOME/.local/bin:$PATH"' >> "$RC"
        echo "    Added ~/.local/bin to PATH in $RC"
    fi
done

echo "==> aura installed: $(~/.local/bin/aura 2>&1 | head -1)"
echo ""
echo "Done. Reload VS Code (Ctrl+Shift+P → Reload Window) to pick up the extension."
echo "Open any .phx file — no folder or settings needed."

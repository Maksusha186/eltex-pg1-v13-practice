
cd "$(dirname "$0")" || exit 1
make -s || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
echo "hello world" > "$T/a.txt"
head -c 1000000 /dev/urandom > "$T/big.bin"
: > "$T/empty.txt"
check() { cmp -s "$1" "$1.copy" && echo "  OK: $1.copy идентичен" || echo "  FAIL: $1.copy"; }

echo "=== 1. pipe, несколько файлов (в т.ч. пустой и 1 МБ) ==="
./copier "$T/a.txt" "$T/big.bin" "$T/empty.txt"; check "$T/a.txt"; check "$T/big.bin"; check "$T/empty.txt"
echo "=== 2. FIFO (-p) ==="
rm -f "$T"/*.copy
./copier -p "$T/chan" "$T/a.txt" "$T/big.bin"; check "$T/a.txt"; check "$T/big.bin"
[ ! -e "$T/chan" ] && echo "  OK: FIFO удалены"
echo "=== 3. несуществующий файл среди существующих (stderr) ==="
./copier "$T/a.txt" "$T/net_takogo" "$T/big.bin"; echo "  код возврата: $?"
echo "=== 4. каталог вместо файла ==="
./copier "$T"; echo "  код возврата: $?"
echo "=== 5. нет аргументов ==="
./copier; echo "  код возврата: $?"
echo "=== 6. -p без имени ==="
./copier -p; echo "  код возврата: $?"
echo "=== 7. неизвестный ключ ==="
./copier -x "$T/a.txt"; echo "  код возврата: $?"
echo "=== 8. -p, но указан занятый канал ==="
mkfifo "$T/busy"; ./copier -p "$T/busy" "$T/a.txt"; echo "  код возврата: $?"
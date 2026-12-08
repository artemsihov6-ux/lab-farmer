"""Проверки ЛР №7. Запуск из корня: python3 tests/test_farmer.py."""
import os
from pathlib import Path
import random
import re
import select
import shlex
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
DEMO = (ROOT / "data/demo.sav").read_bytes()
CC = shlex.split(os.environ.get("CC", "cc"))
FLAGS = ["-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-g",
         "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
SOURCES = sorted((ROOT / "src").glob("*.c"))


def assert_clean(output):
    for error in ("AddressSanitizer", "UndefinedBehaviorSanitizer", "runtime error:"):
        assert error not in output, output


def run(binary, cwd, send=b"", *args, status=0):
    proc = subprocess.run([binary, *args], input=send, cwd=cwd,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5)
    output = proc.stdout.decode("utf-8", errors="replace")
    assert proc.returncode == status, output
    assert_clean(output)
    return output


def replace_field(profile, name, value):
    prefix = name.encode() + b"="
    return b"\n".join(prefix + value.encode() if line.startswith(prefix) else line
                       for line in profile.split(b"\n"))


def profile_fields(profile):
    return dict(line.split("=", 1) for line in profile.decode().splitlines()[1:])


def test_slots(binary, cwd):
    slot = [cwd / f"slot{i}.sav" for i in range(1, 4)]
    out = run(binary, cwd, b"S\nP\nL\n2\n1\n" + b"\x00\n" +
              "Аркадий\nS\n-1\n4\nx\n1\n3\n3\n0\n11\n5\nS\n2\n1\n1\nВера\nS\n3\n0\n".encode())
    assert out.count("Персонаж ещё не создан") >= 2 and "файл сохранения не найден" in out
    assert "[Слот 3]: ПУСТО" in out and "Ошибка! Введите число" in out
    assert "Итоги персонажа Аркадий" in out and "Итоги персонажа Вера" in out
    first, second, third = [profile_fields(path.read_bytes()) for path in slot]
    assert (first["name"], first["day"], first["gold"], first["oil"]) == ("Аркадий", "1", "20", "70")
    assert (second["name"], second["day"], second["gold"], second["oil"]) == ("Аркадий", "2", "15", "75")
    assert (third["name"], third["day"], third["gold"], third["oil"]) == ("Вера", "1", "20", "70")

    before = slot[0].read_bytes()
    out = run(binary, cwd, b"L\n2\n2\nS\n1\n0\nS\n0\nL\n0\n0\n")
    assert "Загружен персонаж Аркадий из slot2.sav." in out
    assert "| День 2 | Золото: 15 | Сохранено:" in out
    assert "Перезаписать slot1.sav" in out and slot[0].read_bytes() == before
    assert "сохранён в" not in out
    out = run(binary, cwd, b"L\n3\nS\n1\n1\n0\n")
    assert "Персонаж сохранён в slot1.sav." in out
    assert profile_fields(slot[0].read_bytes())["name"] == "Вера"
    assert not list(cwd.glob("*.sav.*"))

    # Если назначение стало каталогом, запись завершается ошибкой и не оставляет мусор.
    slot[2].unlink()
    slot[2].mkdir()
    assert "Не удалось сохранить" in run(binary, cwd, "1\nЛев\nS\n3\n1\n0\n".encode())
    assert slot[2].is_dir() and not list(cwd.glob("*.sav.*"))

    path = cwd / "Перенос героя.sav"
    path.write_bytes(replace_field(DEMO, "total_seconds", "123").replace(b"\n", b"\r\n"))
    with subprocess.Popen([binary, str(path)], cwd=cwd, stdin=subprocess.PIPE,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as proc:
        # Дождаться приглашения до отсчёта времени, чтобы проверить именно время героя.
        deadline = time.monotonic() + 5
        initial = b""
        while "Выберите пункт: ".encode() not in initial:
            assert time.monotonic() < deadline and select.select([proc.stdout], [], [], 1)[0]
            chunk = os.read(proc.stdout.fileno(), 4096)
            assert chunk, initial
            initial += chunk
        time.sleep(1.1)
        result = initial + proc.communicate(b"P\nS\n2\n1\n0\n", timeout=5)[0]
        assert proc.returncode == 0, result
    output = result.decode()
    assert_clean(output)
    assert "Загружен персонаж Аркадий" in output
    printed = [int(value) for value in re.findall(r"Общее время игры: (\d+)", output)]
    elapsed = int(profile_fields(slot[1].read_bytes())["total_seconds"])
    assert printed[0] >= 124 and elapsed >= printed[0], output
    assert re.search(r"Аркадий \| День \d+ \| Золото: \d+ \| Сохранено: \d{4}-\d{2}-\d{2} \d{2}:\d{2}", output)


def test_roundtrip(binary, cwd):
    fields = {
        "name": "Иван = Садовод", "max_hp": "151", "hp": "140",
        "max_stamina": "119", "stamina": "71", "gold": "2147483647",
        "attack": "8", "defense": "11", "day": "2147483647", "hour": "23",
        "oil": "79", "light_mode": "3", "steps": "2147483647", "trees": "15",
        "rocks": "18", "heals": "4", "monsters": "8", "deepest_floor": "7",
        "max_hit_dealt": "14", "max_hit_taken": "19", "fastest_floor_seconds": "0",
        "total_seconds": "2147483647",
    }
    fields.update({f"item_{i}": str((i * 3) % 10) for i in range(10)})
    data = DEMO
    for field, value in fields.items():
        data = replace_field(data, field, value)
    source = cwd / "loaded.sav"
    source.write_bytes(data)
    out = run(binary, cwd, b"2\nP\nS\n1\n0\n", str(source))
    assert "Рекорд скорости этажа: 0 сек." in out and "День 2147483647, 23:00" in out
    saved = profile_fields((cwd / "slot1.sav").read_bytes())
    for name, value in fields.items():
        assert saved[name] == value, (name, value, saved[name])
    out = run(binary, cwd, b"3\n2\n1\n1\n0\nS\n2\n0\n", str(source))
    later = profile_fields((cwd / "slot2.sav").read_bytes())
    assert later["day"] == "2147483647" and later["hour"] == "0", out


def test_corrupt(binary, cwd):
    path = cwd / "broken.sav"
    for label, sample in [
        ("empty", b""),
        ("wrong header", DEMO.replace(b"FARMER_SAVE 1", b"FARMER_SAVE 999")),
        ("append garbage", DEMO + b"garbage"),
        ("duplicate", DEMO + b"hp=100\n"),
        ("invalid utf8", DEMO.replace(b"name=", b"name=\xff")),
        ("escape in name", DEMO.replace(b"name=", b"name=\x1b[2J")),
        ("name too long", DEMO.replace(b"name=", b"name=" + b"x" * 50)),
        ("embedded nul", DEMO.replace(b"gold=", b"gold=\0")),
        ("huge file", DEMO + b" " * 4096),
        ("negative gold", replace_field(DEMO, "gold", "-1")),
        ("overflow", replace_field(DEMO, "gold", "9" * 200)),
        ("day zero", replace_field(DEMO, "day", "0")),
        ("hour 24", replace_field(DEMO, "hour", "24")),
        ("hp above max", replace_field(DEMO, "hp", "101")),
        ("stamina above max", replace_field(DEMO, "stamina", "101")),
        ("oil above max", replace_field(DEMO, "oil", "101")),
        ("oil zero with light on", replace_field(DEMO, "oil", "0")),
        ("invalid light", replace_field(DEMO, "light_mode", "42")),
        ("unknown item", replace_field(DEMO, "item_9", "10")),
        ("negative stats", replace_field(DEMO, "steps", "-1")),
        ("impossible floor record", replace_field(DEMO, "fastest_floor_seconds", "0")),
        ("invalid leap date", replace_field(DEMO, "saved_at", "2026-02-29 12:00")),
        ("malformed timestamp", replace_field(DEMO, "saved_at", "2026-1-01x12:00")),
    ]:
        path.write_bytes(sample)
        output = run(binary, cwd, b"0\n", str(path))
        assert "файл сохранения повреждён" in output and "Загружен персонаж" not in output, (label, output)

    # Every shortened prefix except the valid file with only the final newline removed.
    for i in range(len(DEMO) - 1):
        path.write_bytes(DEMO[:i])
        assert "файл сохранения повреждён" in run(binary, cwd, b"0\n", str(path)), i
    path.write_bytes(DEMO.rstrip(b"\n"))
    assert "Загружен персонаж" in run(binary, cwd, b"0\n", str(path))

    (cwd / "slot1.sav").write_bytes(b"corrupt")
    output = run(binary, cwd, "1\nЕгор\nL\n1\n2\n0\n".encode())
    assert "файл сохранения повреждён" in output
    assert "Ферма: Егор" in output and output.count("Итоги персонажа Егор") == 1

    assert "файл сохранения не найден" in run(binary, cwd, b"0\n", "absent.sav")
    assert "файл сохранения повреждён" in run(binary, cwd, b"0\n", str(cwd))
    assert "Использование:" in run(binary, cwd, b"", "a", "b", status=1)
    if hasattr(os, "mkfifo"):
        fifo = cwd / "blocked.sav"
        os.mkfifo(fifo)
        assert "файл сохранения повреждён" in run(binary, cwd, b"0\n", str(fifo))


def test_fuzz(binary, cwd):
    rng = random.Random(7)
    path = cwd / "fuzz.sav"
    for _ in range(250):
        data = bytearray(DEMO)
        for _ in range(rng.randint(1, 15)):
            i = rng.randrange(len(data))
            data[i] = rng.randrange(256)
        path.write_bytes(data)
        # Some mutations still describe a valid profile. Both outcomes must be safe.
        output = run(binary, cwd, b"2\nP\n0\n", str(path))
        assert "повреждён" in output or "Загружен персонаж" in output
    for _ in range(25):
        lines = b"\n".join(rng.randbytes(rng.randrange(1, 120)) for _ in range(20))
        run(binary, cwd, lines + b"\n0\n")


    for _ in range(25):
        # Действительные шаги перемешаны с ошибками и переключением фонаря.
        moves = [rng.choice([b"w", b"a", b"s", b"d", b"???", b"l\n3", b"l\n0"])
                 for _ in range(120)]
        out = run(binary, cwd, b"1\nFuzz\n10\n" + b"\n".join(moves) + b"\n")
        assert "Последнее событие" in out and "Память массива сущностей" in out


def test_regressions(binary, cwd):
    shutil.copyfile(ROOT / "items.txt", cwd / "items.txt")
    shutil.copyfile(ROOT / "input.txt", cwd / "input.txt")
    commands = "1\nПроверка\n2\n4\n9\n1\n7\nДерево\n5\n9\n6\n8\n9\nполив\n10\nS\nP\nsave\nload\nL\n3\n"
    out = run(binary, cwd, commands.encode())
    assert "M - монстр" in out and "Последнее событие" in out
    assert out.count("Неизвестная команда") >= 3
    assert "Память массива сущностей" in out and "Итоги персонажа Проверка" in out
    assert not list(cwd.glob("slot*.sav"))
    assert (cwd / "output.txt").stat().st_size and (cwd / "diary.txt").stat().st_size
    (cwd / "items.txt").write_bytes(b"99999999999999999999 broken\n1 Oak\r\n")
    assert "Oak" in run(binary, cwd, b"1\nName\n2\n0\n")
    (cwd / "items.txt").unlink()
    (cwd / "input.txt").unlink()
    out = run(binary, cwd, b"9\n0\n")
    assert "использованы названия по умолчанию" in out and "не удалось открыть файл input.txt" in out
    out = run(binary, cwd, b"1\r\n" + b"A" * 32 + b"\r\n0\r\n")
    assert "Добро пожаловать на ферму, " + "A" * 32 in out
    too_long = b"1" + b" " * 200 + b"\n"
    out = run(binary, cwd, too_long + b"0\n")
    assert "Строка слишком длинная" in out and "Как вас зовут" not in out
    out = run(binary, cwd, "1\nСтарый\n1\n1\n".encode())
    assert "Итоги персонажа Старый" in out


def main():
    with tempfile.TemporaryDirectory(prefix="farmer-tests-") as work:
        work = Path(work)
        binary = work / "farmer"
        units = work / "units"
        subprocess.run(CC + FLAGS + [*SOURCES, "-o", binary], check=True)
        other = [path for path in SOURCES if path.name not in {"main.c", "adventure.c"}]
        subprocess.run(CC + FLAGS + [ROOT / "src/tests/test_adventure.c", *other, "-o", units], check=True)
        for test in (test_slots, test_roundtrip, test_corrupt, test_fuzz, test_regressions):
            cwd = work / test.__name__
            cwd.mkdir()
            test(binary, cwd)
            print(f"{test.__name__}: OK", flush=True)
        assert "Память массива сущностей" in run(units, work)
        assert "Этаж 3" in (work / "diary.txt").read_text()
        print("400 этажей, бой, добыча, аптечки, таймеры и эвакуация: OK")


if __name__ == "__main__":
    main()

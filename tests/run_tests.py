"""Запуск всех тестов без pytest: py tests/run_tests.py

Сделано специально без внешних зависимостей: на машине может не быть pytest,
а стандартной библиотеки достаточно.
"""
import pathlib
import sys
import traceback

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))   # чтобы тесты видели can_parser
sys.path.insert(0, str(ROOT / "tests"))     # чтобы тесты видели bms_model

# Модули с тестами. Порядок не важен, каждый независим.
MODULES = ["test_can_parser", "test_bms_logic"]


def collect(module_name):
    """Берём из модуля все функции с префиксом test_."""
    try:
        mod = __import__(module_name)
    except ImportError as e:
        print(f"SKIP {module_name}: {e}")
        return []
    return [(module_name, name, fn) for name, fn in vars(mod).items()
            if name.startswith("test_") and callable(fn)]


def main():
    cases = []
    for name in MODULES:
        cases.extend(collect(name))

    passed = 0
    failed = 0
    for mod_name, fn_name, fn in cases:
        try:
            fn()
            print(f"PASS {mod_name}.{fn_name}")
            passed += 1
        except Exception:
            failed += 1
            print(f"FAIL {mod_name}.{fn_name}")
            traceback.print_exc()

    print(f"\n{passed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
import pathlib
import sys

# Добавляем scripts/ в путь поиска, чтобы тесты видели can_parser
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "scripts"))
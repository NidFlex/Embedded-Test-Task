import re
from typing import Optional

BUTTON_NAMES = {
    0: "Кнопка 1",
    2: "Кнопка 2",
}

def parse_log(filepath: str):
    prev_mask: Optional[int] = None
    prev_pressed = set()
    
    pattern = re.compile(
        r"(?P<time>[\d:.]+)\s*\|\s*ID:\s*(?P<id>0x[\dA-Fa-f]+)\s*\|\s*\d+\s*\|\s*(?P<data>[\dA-Fa-f ]+)"
    )
    
    with open(filepath, "r") as f:
        for line in f:
            m = pattern.match(line.strip())
            if not m:
                continue
            
            if m.group("id").upper() != "0X205":
                continue
            
            data_bytes = bytes.fromhex(m.group("data").replace(" ", ""))
            if len(data_bytes) < 1:
                continue
            
            current_mask = data_bytes[0]
            timestamp = m.group("time")
            
            if prev_mask is None:
                prev_mask = current_mask
                prev_pressed = bits_to_buttons(current_mask)
                continue
            
            if current_mask != prev_mask:
                curr_pressed = bits_to_buttons(current_mask)
                
                just_pressed = curr_pressed - prev_pressed
                just_released = prev_pressed - curr_pressed
                
                for btn in just_pressed:
                    print(f"[{timestamp}] Событие: Нажата {BUTTON_NAMES.get(btn, f'Кнопка bit{btn}')}")
                for btn in just_released:
                    print(f"[{timestamp}] Событие: Отпущена {BUTTON_NAMES.get(btn, f'Кнопка bit{btn}')}")
                
                prev_mask = current_mask
                prev_pressed = curr_pressed


def bits_to_buttons(mask: int) -> set:
    return {i for i in range(8) if mask & (1 << i)}


if __name__ == "__main__":
    import sys
    if len(sys.argv) < 2:
        print("Usage: python can_parser.py <log_file>")
        sys.exit(1)
    parse_log(sys.argv[1])
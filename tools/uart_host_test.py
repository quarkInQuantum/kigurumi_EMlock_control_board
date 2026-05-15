"""
锁控板 C011 上位机串口测试程序
===============================
协议: UART 115200 8N1, 二进制帧, XOR 校验
用法:
  python uart_host_test.py COM5              # 交互模式
  python uart_host_test.py COM5 read         # 读取一次状态
  python uart_host_test.py COM5 touch_off    # 关闭触摸/蜂鸣
  python uart_host_test.py COM5 touch_on     # 打开触摸/蜂鸣
  python uart_host_test.py COM5 reset_en     # 使能复位
  python uart_host_test.py COM5 reset        # 复位 C011 (进入 Bootloader)

依赖: pip install pyserial
"""

import sys
import time
import struct
import serial
from typing import Tuple, Optional

# ── 协议常量 ────────────────────────────────────────────
HEADER_HOST  = 0x5A
HEADER_C011  = 0xA5
CMD_READ     = 0x01
CMD_WRITE    = 0x02
CMD_RESET    = 0x7F
CMD_NAK      = 0x00

# FLAGS 位
FLAG_TOUCH_BUZZ_DIS = 0x01
FLAG_LOCK_LEFT      = 0x02
FLAG_LOCK_RIGHT     = 0x04
FLAG_TPS2116_ST     = 0x08
FLAG_BQ25173_CHG    = 0x10
FLAG_DEEP_SLEEP     = 0x20
FLAG_RESET_EN       = 0x40
FLAG_RSVD           = 0x80

FLAG_NAMES = {
    FLAG_TOUCH_BUZZ_DIS: "触摸/蜂鸣关闭",
    FLAG_LOCK_LEFT:      "左锁打开",
    FLAG_LOCK_RIGHT:     "右锁打开",
    FLAG_TPS2116_ST:     "USB 5V 供电",
    FLAG_BQ25173_CHG:    "超级电容充电中",
    FLAG_DEEP_SLEEP:     "深度睡眠",
    FLAG_RESET_EN:       "复位允许",
    FLAG_RSVD:           "(保留)",
}

# ── 帧操作 ─────────────────────────────────────────────
def compute_xor(data: bytes) -> int:
    x = 0
    for b in data:
        x ^= b
    return x

def build_frame(cmd: int, payload: bytes = b"") -> bytes:
    """构建主机 → C011 请求帧"""
    frame = bytes([HEADER_HOST, cmd, len(payload)]) + payload
    return frame + bytes([compute_xor(frame)])

def parse_response(raw: bytes) -> Optional[Tuple[int, int, bytes, int]]:
    """
    解析 C011 → 主机应答帧
    返回 (cmd, datalen, data, xor_expected) 或 None
    """
    if len(raw) < 4:
        return None
    if raw[0] != HEADER_C011:
        return None
    cmd = raw[1]
    datalen = raw[2]
    if len(raw) < 4 + datalen:
        return None
    data = raw[3:3 + datalen]
    xor_byte = raw[3 + datalen]
    expected = compute_xor(raw[:3 + datalen])
    return cmd, datalen, data, expected, xor_byte

# ── 命令 ───────────────────────────────────────────────
def send_wake_and_frame(ser: serial.Serial, frame: bytes):
    """发送 STOP0 唤醒字节 0x00, 停顿后发送命令帧"""
    ser.write(b'\x00')      # 触发 PA12 EXTI 下降沿唤醒 MCU
    ser.flush()
    time.sleep(0.01)         # 等待 STOP0 → Run 切换 (HSI 稳定 ~10µs, 留足余量)

def cmd_read_status(ser: serial.Serial) -> dict:
    """发送 READ_STATUS 并解析应答"""
    frame = build_frame(CMD_READ)
    send_wake_and_frame(ser, frame)
    ser.write(frame)
    ser.flush()
    time.sleep(0.15)  # 等待应答 (主循环 ~100ms + 处理)

    raw = ser.read(ser.in_waiting or 16)
    if not raw:
        return {"error": "无应答 (超时)"}

    result = parse_response(raw)
    if result is None:
        return {"error": f"帧解析失败, raw={raw.hex(' ')}"}

    cmd, datalen, data, expected, actual = result

    if cmd == CMD_NAK:
        err_msgs = {0x01: "无效命令码", 0x02: "XOR校验错误",
                    0x03: "RESET被禁止", 0x04: "帧超时"}
        code = data[0] if datalen >= 1 else 0xFF
        return {"error": f"NAK: {err_msgs.get(code, f'未知({code:02X})')}"}

    if cmd != CMD_READ or datalen != 3:
        return {"error": f"非预期应答: CMD={cmd:02X} LEN={datalen}"}

    if expected != actual:
        return {"error": f"XOR 错误: 期望{expected:02X}, 实际{actual:02X}"}

    adc_h, adc_l, flags = data[0], data[1], data[2]
    adc_value = ((adc_h << 4) | (adc_l >> 4)) & 0xFFF
    touch1 = (adc_l & 0x01) != 0  # PA0
    touch2 = (adc_l & 0x02) != 0  # PA1

    return {
        "adc_raw": adc_value,
        "adc_h": adc_h,
        "adc_l": adc_l,
        "touch1": touch1,
        "touch2": touch2,
        "flags": flags,
        "flags_decoded": decode_flags(flags),
    }

def cmd_write_flags(ser: serial.Serial, flags: int) -> dict:
    """发送 WRITE_FLAGS 并解析应答"""
    frame = build_frame(CMD_WRITE, bytes([flags]))
    send_wake_and_frame(ser, frame)
    ser.write(frame)
    ser.flush()
    time.sleep(0.15)

    raw = ser.read(ser.in_waiting or 16)
    if not raw:
        return {"error": "无应答"}

    result = parse_response(raw)
    if result is None:
        return {"error": f"帧解析失败, raw={raw.hex(' ')}"}

    cmd, datalen, data, expected, actual = result

    if cmd == CMD_NAK:
        code = data[0] if datalen >= 1 else 0xFF
        return {"error": f"NAK: {code:02X}"}

    if cmd != CMD_WRITE or datalen != 1:
        return {"error": f"非预期应答: CMD={cmd:02X} LEN={datalen}"}

    if expected != actual:
        return {"error": f"XOR 错误: 期望{expected:02X}, 实际{actual:02X}"}

    returned_flags = data[0]
    return {
        "written": flags & (FLAG_TOUCH_BUZZ_DIS | FLAG_RESET_EN),
        "returned": returned_flags,
        "flags_decoded": decode_flags(returned_flags),
    }

def cmd_reset(ser: serial.Serial) -> dict:
    """发送 RESET (需提前设置 RESET_EN)"""
    frame = build_frame(CMD_RESET)
    send_wake_and_frame(ser, frame)
    ser.write(frame)
    ser.flush()
    time.sleep(0.15)

    raw = ser.read(ser.in_waiting or 16)
    if not raw:
        return {"error": "无应答 (C011 可能已跳转 Bootloader)"}

    result = parse_response(raw)
    if result is None:
        return {"error": f"帧解析失败, raw={raw.hex(' ')}"}

    cmd, datalen, data, expected, actual = result

    if cmd == CMD_NAK:
        code = data[0] if datalen >= 1 else 0xFF
        err_msgs = {0x01: "无效命令码", 0x02: "XOR校验错误",
                    0x03: "RESET被禁止 (先发 reset_en)", 0x04: "帧超时"}
        return {"error": f"NAK: {err_msgs.get(code, f'未知({code:02X})')}"}

    if cmd != CMD_RESET:
        return {"error": f"非预期应答: CMD={cmd:02X}"}

    return {"ok": True, "msg": "C011 已应答, 正在跳转 System Memory Bootloader...",
            "note": "串口即将断开, C011 进入固件更新模式"}

def cmd_bootloader_test(ser: serial.Serial) -> dict:
    """完整 Bootloader 跳转测试: reset_en → reset → 验证 bootloader 响应"""
    print("  [1/4] 使能 RESET_EN...")
    r = cmd_write_flags(ser, FLAG_RESET_EN)
    if "error" in r:
        return {"error": f"使能 RESET_EN 失败: {r['error']}"}
    print(f"    ✅ RESET_EN 已使能")
    time.sleep(0.1)

    print("  [2/4] 发送 RESET 命令...")
    frame = build_frame(CMD_RESET)
    send_wake_and_frame(ser, frame)
    ser.write(frame)
    ser.flush()
    time.sleep(0.15)

    raw = ser.read(ser.in_waiting or 16)
    if not raw:
        # C011 可能已跳转, 继续下一步
        print("    (未收到 ACK, C011 可能已直接跳转)")
    else:
        result = parse_response(raw)
        if result is not None:
            cmd, datalen, data, expected, actual = result
            if cmd == CMD_RESET or cmd == CMD_NAK:
                print(f"    ✅ 收到 ACK/NAK, C011 正在跳转...")

    print("  [3/4] 等待 C011 进入 System Memory Bootloader...")
    ser.reset_input_buffer()
    time.sleep(5)

    print("  [4/4] 发送 0x7F 验证 Bootloader 响应...")
    # STM32 bootloader protocol: 发送 0x7F 触发自动波特率检测, 应回复 0x79 (ACK)
    ser.write(b'\x7F')
    ser.flush()
    time.sleep(0.2)

    resp = ser.read(1)
    if resp == b'\x79':
        return {"ok": True, "msg": "Bootloader 正确响应 0x79 ✅",
                "note": "C011 已成功跳转 System Memory Bootloader, 可进行固件更新"}
    elif resp:
        return {"error": f"Bootloader 响应异常: 期望 0x79, 实际 0x{resp.hex()}"}
    else:
        return {"error": "Bootloader 无响应 (超时) — 跳转可能失败"}

# ── 解析 ───────────────────────────────────────────────
def adc_to_voltage(adc_raw: int) -> float:
    """根据五点校准数据分段线性插值估算输入电源电压
    校准点: 10V→1237, 9.5V→1184, 7.5V→960, 6.5V→850, 6.0V→792
    """
    cal = [(792, 6.0), (850, 6.5), (960, 7.5), (1184, 9.5), (1237, 10.0)]
    if adc_raw <= cal[0][0]:
        return round(adc_raw * cal[0][1] / cal[0][0], 2)
    if adc_raw >= cal[-1][0]:
        return round(adc_raw * cal[-1][1] / cal[-1][0], 2)
    for i in range(len(cal) - 1):
        r0, v0 = cal[i]
        r1, v1 = cal[i + 1]
        if r0 <= adc_raw <= r1:
            v = v0 + (v1 - v0) * (adc_raw - r0) / (r1 - r0)
            return round(v, 2)
    return round(adc_raw * 10.0 / 1237.0, 2)  # fallback


def decode_flags(flags: int) -> list:
    """将 flags 字节解码为可读字符串列表"""
    result = []
    for mask, name in FLAG_NAMES.items():
        if flags & mask:
            result.append(name)
    if not result:
        result.append("(全部为 0 — 正常状态)")
    return result

def print_result(result: dict):
    """格式化打印结果"""
    if "error" in result:
        print(f"  ❌ 错误: {result['error']}")
        return

    if "adc_raw" in result:
        v = adc_to_voltage(result['adc_raw'])
        t1 = "●" if result["touch1"] else "○"
        t2 = "●" if result["touch2"] else "○"
        print(f"  📊 ADC 原始值: {result['adc_raw']} (0x{result['adc_raw']:03X})")
        print(f"     高字节={result['adc_h']:02X}, 低字节={result['adc_l']:02X}")
        print(f"  🔋 输入电压: {v}V")
        print(f"  👆 触摸状态: TOUCH1(PA0)={t1}  TOUCH2(PA1)={t2}")
        print(f"  🏷  FLAGS: 0x{result['flags']:02X} ({result['flags']:08b})")
        for s in result["flags_decoded"]:
            print(f"      • {s}")

    elif "returned" in result:
        print(f"  ✅ 写入完成, C011 回读 FLAGS=0x{result['returned']:02X}")
        for s in result["flags_decoded"]:
            print(f"      • {s}")

    elif "ok" in result:
        print(f"  ✅ {result['msg']}")
        if "note" in result:
            print(f"  ℹ  {result['note']}")

# ── 交互模式 ────────────────────────────────────────────
MENU = """
┌──────────────────────────────────────────┐
│      C011 锁控板 上位机测试工具          │
├──────────────────────────────────────────┤
│  r  读取状态 (READ_STATUS)               │
│  t0 关闭触摸/蜂鸣 (TOUCH_BUZZ_DIS=1)     │
│  t1 打开触摸/蜂鸣 (TOUCH_BUZZ_DIS=0)     │
│  e1 使能复位  (RESET_EN=1)               │
│  e0 禁止复位  (RESET_EN=0)               │
│  rst 复位 C011 (需先执行 e1)             │
│  boot 测试 Bootloader 跳转               │
│  q  退出                                 │
└──────────────────────────────────────────┘
"""

def interactive_mode(ser: serial.Serial):
    print(MENU)
    while True:
        try:
            choice = input("> ").strip().lower()
        except (EOFError, KeyboardInterrupt):
            print()
            break

        if choice == 'q':
            break
        elif choice == 'r':
            print("→ 发送 READ_STATUS...")
            print_result(cmd_read_status(ser))
        elif choice == 't0':
            print("→ 发送 WRITE_FLAGS (TOUCH_BUZZ_DIS=1)...")
            # 先读取当前状态, 保留 RESET_EN
            print_result(cmd_write_flags(ser, FLAG_TOUCH_BUZZ_DIS))
        elif choice == 't1':
            print("→ 发送 WRITE_FLAGS (TOUCH_BUZZ_DIS=0)...")
            print_result(cmd_write_flags(ser, 0x00))
        elif choice == 'e1':
            print("→ 发送 WRITE_FLAGS (RESET_EN=1)...")
            print_result(cmd_write_flags(ser, FLAG_RESET_EN))
        elif choice == 'e0':
            print("→ 发送 WRITE_FLAGS (RESET_EN=0)...")
            print_result(cmd_write_flags(ser, 0x00))
        elif choice == 'rst':
            print("→ 发送 RESET...")
            print_result(cmd_reset(ser))
        elif choice == 'boot':
            print("→ Bootloader 跳转测试...")
            print_result(cmd_bootloader_test(ser))
        else:
            print("  未知命令, 请输入 r/t0/t1/e1/e0/rst/boot/q")

# ── 命令行模式 ──────────────────────────────────────────
CMDS = {
    "read":      ("读取状态", lambda s: print_result(cmd_read_status(s))),
    "touch_off": ("关闭触摸", lambda s: print_result(cmd_write_flags(s, FLAG_TOUCH_BUZZ_DIS))),
    "touch_on":  ("打开触摸", lambda s: print_result(cmd_write_flags(s, 0x00))),
    "reset_en":  ("使能复位", lambda s: print_result(cmd_write_flags(s, FLAG_RESET_EN))),
    "reset_dis": ("禁止复位", lambda s: print_result(cmd_write_flags(s, 0x00))),
    "reset":     ("复位C011", lambda s: print_result(cmd_reset(s))),
    "bootloader":("测试Bootloader跳转", lambda s: print_result(cmd_bootloader_test(s))),
}

# ── 入口 ────────────────────────────────────────────────
def main():
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)

    port = sys.argv[1]
    mode = sys.argv[2] if len(sys.argv) > 2 else "interactive"

    print(f"打开串口 {port} (115200 8N1)...")
    try:
        ser = serial.Serial(port, 115200, timeout=0.5)
        ser.reset_input_buffer()
        ser.reset_output_buffer()
    except Exception as e:
        print(f"无法打开串口: {e}")
        sys.exit(1)

    print(f"已连接 {ser.name}\n")

    try:
        if mode == "interactive":
            interactive_mode(ser)
        elif mode in CMDS:
            desc, func = CMDS[mode]
            print(f"执行: {desc}")
            func(ser)
        else:
            print(f"未知命令: {mode}")
            print(f"可用命令: {', '.join(CMDS.keys())} 或 interactive")
    finally:
        ser.close()
        print("串口已关闭")

if __name__ == "__main__":
    main()

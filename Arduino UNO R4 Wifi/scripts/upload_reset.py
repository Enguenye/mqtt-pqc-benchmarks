"""Project-local UNO R4 Windows reset workaround; does not flash the device."""


def touch_windows_port(port, baudrate, serial_factory, sleep):
    # Arduino CLI #2234: do not leave Windows DTR low for the next uploader.
    # PySerial defaults to asserted DTR when opening a port.
    try:
        with serial_factory(port=port, baudrate=baudrate):
            pass
    except Exception as exc:
        raise RuntimeError(
            f"Could not request bootloader reset on {port}: {exc}. "
            "Close all serial monitors and verify the board's COM port."
        ) from exc
    sleep(0.4)


def install_windows_reset(env, host_platform, serial_factory, sleep):
    if (host_platform != "win32" or env.subst("$BOARD") != "uno_r4_wifi"
            or env.subst("$UPLOAD_PROTOCOL") != "sam-ba"):
        return False

    def touch_serial_port(environment, port, baudrate):
        resolved_port = environment.subst(port)
        print(f"UNO R4 Windows reset: {resolved_port} at {baudrate} bps "
              "(no explicit DTR-low)")
        touch_windows_port(resolved_port, baudrate, serial_factory, sleep)

    env.AddMethod(touch_serial_port, "TouchSerialPort")
    return True

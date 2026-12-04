
import can
import time

# Configurazione adattatore PCAN-USB
bus = can.Bus(
    interface="pcan",
    channel="PCAN_USBBUS1",
    bitrate=250000
)

contatore = 1

try:
    while True:

        # Ultimo byte incrementale (0-255)
        byte_incrementale = contatore % 256

        dati = [
            0x01,               # DATA[0]
            0x10,               # DATA[1]
            0x00,               # DATA[2]
            0x20,               # DATA[3]
            0x00,               # DATA[4]
            0x11,               # DATA[5]
            0x00,               # DATA[6]
            byte_incrementale   # DATA[7]
        ]

        # Creo il frame CAN
        msg = can.Message(
            arbitration_id=0x100,
            is_extended_id=False,
            dlc=8,
            data=dati
        )

        # Trasmetto il frame sul bus CAN
        bus.send(msg, timeout=1.0)

        # Converto tutti i DATA in esadecimale
        data_hex = " ".join(f"{byte:02X}" for byte in msg.data)

        print(
            f"Frame {contatore} | "
            f"ID: 0x{msg.arbitration_id:03X} | "
            f"DLC: {msg.dlc} | "
            f"DATA: {data_hex}"
        )

        contatore += 1

        # Intervallo tra i frame: 100 ms
        time.sleep(0.100)

except KeyboardInterrupt:
    print("\nTrasmissione interrotta dall'utente")

finally:
    bus.shutdown()
    print("PCAN-USB rilasciato")

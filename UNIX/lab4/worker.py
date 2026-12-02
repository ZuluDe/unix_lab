import json
import math
import os
import socket
import struct
import time
import wave
import pika

RABBIT_HOST = os.getenv("RABBIT_HOST", "rabbitmq")
WORKER_ID = socket.gethostname()
OUTPUT_DIR = "/app/output"

os.makedirs(OUTPUT_DIR, exist_ok=True)


def synth(filepath, freq, duration):
    sample_rate = 44100
    num_samples = int(sample_rate * duration)

    with wave.open(filepath, "w") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(sample_rate)

        frames = bytearray()
        for i in range(num_samples):
            t = i / sample_rate

            signal = 0.0
            for harmonic in range(1, 9):
                signal += (1.0 / harmonic) * math.sin(2.0 * math.pi * freq * harmonic * t)

            envelope = min(t / 0.05, (duration - t) / 0.05, 1.0)
            value = int(signal * envelope * 10000)
            frames.extend(struct.pack("<h", value))

        wav.writeframes(frames)


while True:
    try:
        connection = pika.BlockingConnection(pika.ConnectionParameters(host=RABBIT_HOST))
        break
    except pika.exceptions.AMQPConnectionError:
        print(f"(Worker {WORKER_ID}) Ожидает запуска RabbitMQ", flush=True)
        time.sleep(3)

channel = connection.channel()
channel.queue_declare(queue="notes_queue")
channel.basic_qos(prefetch_count=1)


def callback(ch, method, properties, body):
    task = json.loads(body.decode("utf-8"))
    task_id = task["id"]
    note = task["note"]
    freq = task["freq"]
    duration = task["duration"]

    print(f"(Worker {WORKER_ID}) Синтезирует ноту ({note}) №{task_id}", flush=True)

    filename = f"{task_id:03d}_{note}_{WORKER_ID}.wav"
    filepath = os.path.join(OUTPUT_DIR, filename)

    synth(filepath, freq, duration)

    print(f"(Worker {WORKER_ID}) Готово: {filename}", flush=True)
    ch.basic_ack(delivery_tag=method.delivery_tag)


channel.basic_consume(queue="notes_queue", on_message_callback=callback)
print(f"(Worker {WORKER_ID}) Запущен", flush=True)
channel.start_consuming()

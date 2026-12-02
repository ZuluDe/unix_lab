import json
import os
import time
import pika

RABBIT_HOST = os.getenv("RABBIT_HOST", "rabbitmq")

NOTES = [
    ("C4_Do", 261.63),
    ("D4_Re", 293.66),
    ("E4_Mi", 329.63),
    ("F4_Fa", 349.23),
    ("G4_Sol", 392.00),
    ("A4_La", 440.00),
    ("B4_Si", 493.88),
]

while True:
    try:
        connection = pika.BlockingConnection(pika.ConnectionParameters(host=RABBIT_HOST))
        break
    except pika.exceptions.AMQPConnectionError:
        print("(Producer) Ожидает запуска RabbitMQ", flush=True)
        time.sleep(3)

channel = connection.channel()
channel.queue_declare(queue="notes_queue")

task_id = 1
while True:
    note_name, freq = NOTES[(task_id - 1) % len(NOTES)]

    task = {
        "id": task_id,
        "note": note_name,
        "freq": freq,
        "duration": 4.0,
    }

    body = json.dumps(task).encode("utf-8")
    channel.basic_publish(exchange="", routing_key="notes_queue", body=body)

    print(f"(Producer) Отправил задачу №{task_id}: нота {note_name} ({freq} Гц)", flush=True)

    task_id += 1
    time.sleep(1.0)

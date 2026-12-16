"""Generate one complete spoken line per countdown value with Piper (build time only)."""
import argparse
import io
import wave
from pathlib import Path

def phrase(n):
    if n == 0:
        return "С Новым годом! Пусть он принесёт вам радость и счастье!"
    hundreds = ["", "сто", "двести", "триста"]
    tens = ["", "", "двадцать", "тридцать", "сорок", "пятьдесят",
            "шестьдесят", "семьдесят", "восемьдесят", "девяносто"]
    small = ["", "один", "два", "три", "четыре", "пять", "шесть", "семь",
             "восемь", "девять", "десять", "одиннадцать", "двенадцать",
             "тринадцать", "четырнадцать", "пятнадцать", "шестнадцать",
             "семнадцать", "восемнадцать", "девятнадцать"]
    rest = n % 100
    words = [hundreds[n // 100], tens[rest // 10], small[rest if rest < 20 else rest % 10]]
    number = " ".join(filter(None, words))
    last = 0 if 11 <= rest <= 14 else n % 10
    noun = "день" if last == 1 else "дня" if 2 <= last <= 4 else "дней"
    verb = "остался" if last == 1 else "осталось"
    return f"До Нового года {verb} {number} {noun}!"

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("cache", type=Path)
    args = parser.parse_args()
    from piper_tts import PiperVoice, SynthesisConfig
    voice = PiperVoice.load(str(args.model))
    config = SynthesisConfig(length_scale=1.04, noise_scale=0.46, noise_w_scale=0.30)
    args.cache.mkdir(exist_ok=True, parents=True)
    for n in range(366):
        path = args.cache / f"{n:03}.wav"
        if path.is_file():
            continue
        data = io.BytesIO()
        with wave.open(data, "wb") as w:
            voice.synthesize_wav(phrase(n), w, syn_config=config)
        with wave.open(io.BytesIO(data.getvalue()), "rb") as w:
            assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (22050, 1, 2)
            assert 22050 < w.getnframes() < 220500, n
        path.write_bytes(data.getvalue())
        print(n, phrase(n), flush=True)

if __name__ == "__main__":
    main()

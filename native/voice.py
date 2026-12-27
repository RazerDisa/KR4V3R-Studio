"""Private PCM pipe from Studio. No recording, transcript logs or network."""
import ctypes as c
import json
import os
import sys
import time

def matches(result, key):
    return any(w['word'] == key and w['conf'] >= 0.80 for w in result.get('result', []))

def main():
    rate, key = int(sys.argv[1]), sys.argv[2]
    directory = os.path.abspath('vosk')
    with os.add_dll_directory(directory):
        lib = c.CDLL(os.path.join(directory, 'libvosk.dll'))
    ptr, string, integer = c.c_void_p, c.c_char_p, c.c_int
    def bind(name, result, *args):
        f = getattr(lib, 'vosk_' + name)
        f.argtypes, f.restype = args, result
        return f
    bind('set_log_level', None, integer)(-1)
    model = bind('model_new', ptr, string)(b'vosk-model-small-ru-0.22')
    if not model:
        raise RuntimeError('Model unavailable')
    lookup = bind('model_find_word', integer, ptr, string)
    if lookup(model,key.encode()) < 0:
        print('UNKNOWN',flush=True)
        if '--test' in sys.argv:
            raise RuntimeError('Missing default keyword')
        return
    grammar = json.dumps([key, '[unk]'],ensure_ascii=False).encode()
    rec = bind('recognizer_new_grm', ptr, ptr, c.c_float, string)(model, rate, grammar)
    if not rec:
        raise RuntimeError('Recognizer unavailable')
    bind('recognizer_set_words', None, ptr, integer)(rec, 1)
    accept = bind('recognizer_accept_waveform', integer, ptr, string, integer)
    result = bind('recognizer_result', string, ptr)
    if '--test' in sys.argv:
        assert accept(rec, bytes(rate*2), rate*2) >= 0
        assert matches({'result':[{'word':key,'conf':0.99}]},key)
        assert not matches({'result':[{'word':key+'ы','conf':1}]},key)
        assert not matches({'result':[{'word':key,'conf':0.3}]},key)
        print('VOICE_OK')
        return
    print('READY',flush=True)
    earliest = 0
    while data := sys.stdin.buffer.read(4096):
        state = accept(rec, data, len(data))
        if state < 0:
            raise RuntimeError('Audio decoding failed')
        if state and matches(json.loads(result(rec)),key) and time.monotonic() >= earliest:
            print('CLIP',flush=True)
            earliest = time.monotonic()+15

if __name__ == '__main__':
    main()

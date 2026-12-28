# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LPZ (NexoVR). Additional terms under GPL section 7: see NOTICE.md
# O Quest de mentira: manda a cabeca e as maos (UDP 47360), recebe o video (TCP 47361) e guarda tudo.
# quest_falso.py <pasta> <segundos> [atraso antes de atender]
import json, math, socket, struct, sys, threading, time
pasta, seg, atraso = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 0
time.sleep(atraso)
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.setsockopt(1, 2, 1); s.bind(('127.0.0.1', 47360)); s.settimeout(.002)
quadros, envios = [], []
fim = time.monotonic() + seg
def video():
    l = socket.socket(); l.setsockopt(1, 2, 1); l.bind(('127.0.0.1', 47361)); l.listen(1); l.settimeout(1)
    f = open(pasta + '/v.h264', 'wb'); g = open(pasta + '/v.nv12', 'wb') if pasta.endswith('/chip') else None
    while time.monotonic() < fim:
        try: c, _ = l.accept()
        except OSError: continue
        c.sendall(bytes(32)); time.sleep(.3); c.sendall(b'K' + (b'C\1\0\0\0' if pasta.endswith('/chip') else b''))      # como o app: o ajuste e o pedido de um quadro inteiro
        c.settimeout(1); b = bytearray()
        while time.monotonic() < fim:
            try: d = c.recv(1 << 20)
            except socket.timeout: continue
            if not d: break
            b += d
            while len(b) >= 40:
                mag, tipo, ch, w, n, h = struct.unpack_from('<IBBHIH', b)
                if len(b) < 40 + n: break
                if tipo != 1: envios.append((time.monotonic(), tipo, ch, w, h, n))
                if g and w == 3840 and n > 9000000 and tipo != 1:
                    i = b.find(b'\0\0\0\1' + (b'\x26' if ch else b'\x02') + b'\1', 40); g.write(b[i + 6:i + 6 + w*h*3//2])
                elif w != 3840: f.write(b[40:40 + n])
                del b[:40 + n]
    f.close()
t = threading.Thread(target=video); t.start()
def q(yaw, pitch):
    a, b, c, d = math.sin(yaw/2), math.cos(yaw/2), math.sin(pitch/2), math.cos(pitch/2)
    return (b*c, a*d, -a*c, b*d)
quem, seq, z, prox = None, 0, time.monotonic(), 0
giros = {}
while time.monotonic() < fim:
    try:
        m, e = s.recvfrom(256)
        if m[:4] == b'FANH': quem = e; s.sendto(b'FANO' + bytes(76), e)
        elif m[:4] == b'FANQ':
            n, sq = struct.unpack_from('<II', m, 4)
            quadros.append(dict(n=n, seq=sq, formato=m[14], pos=struct.unpack_from('<3f', m, 16), q=struct.unpack_from('<4f', m, 28), tan=struct.unpack_from('<4f', m, 44)))
    except socket.timeout: pass
    a = time.monotonic()
    if quem and a >= prox:
        prox = a + 1/72; seq += 1; tt = a - z; g = q(.6*math.sin(tt), .2*math.sin(1.7*tt)); giros[seq] = g
        centro = int(pasta.endswith('/centro') and tt >= 3)                       # the player centres anew
        salto = pasta.endswith('/maos') and 5.5 <= tt < 5.54                       # a head speed that is not one, for 40 ms
        c = bytearray(80); c[:4] = b'FAN1'; struct.pack_into('<IIHHQ', c, 4, seq, 7, 3, centro, 500 + int(tt*1e6))
        struct.pack_into('<3f4f3f3ff', c, 24, .1*math.sin(tt), 1.6, 0, *g, 20*salto, 0, 0, 0, 40*salto, 0, .063); s.sendto(c, quem)
        if pasta.endswith('/maos') and 1 <= tt < 6:      # bare hands 19 cm apart, 30 cm up and down; only the right one from 3.5 s, none after 6 s
            y = 1.1 + .15*math.sin(2*tt); c = bytearray(80); c[:4] = b'FANP'; struct.pack_into('<IIH', c, 4, seq, 7, 3 if tt < 3.5 else 2)
            struct.pack_into('<Q', c, 16, 500 + int(tt*1e6)); struct.pack_into('<6f', c, 24, -.095, y, -.4, .095, y, -.4); s.sendto(c, quem)
        if pasta.endswith(('/solta', '/lenta', '/acena')) and 1 <= tt:      # both seen; the left lets go at 3 s: into the lap, then the right moves alone (solta; lenta: slower, hardly shaking it), or waves (acena)
            f = min(max(tt - 3, 0)/.3, 1); e = [-.095 - .355*f, 1.1 - .25*f, -.4 + .3*f]; y = 1.1
            if not pasta.endswith('/acena'): y += .15*math.sin((1.2 if pasta.endswith('/lenta') else 2)*max(tt - 3.9, 0))
            else: e[1] += .15*math.sin(4*max(tt - 3.3, 0))
            c = bytearray(80); c[:4] = b'FANP'; struct.pack_into('<IIH', c, 4, seq, 7, 3); struct.pack_into('<Q', c, 16, 500 + int(tt*1e6))
            struct.pack_into('<6f', c, 24, *e, .095, y, -.4); s.sendto(c, quem)
        for l in (0, 1):
            if pasta.endswith(('/maos', '/solta', '/lenta', '/acena')):                  # no Touch in hand
                c = bytearray(80); c[:4] = b'FANC'; struct.pack_into('<IIH', c, 4, seq, 7, l << 2); c[78] = c[79] = 128; s.sendto(c, quem); continue
            c = bytearray(80); c[:4] = b'FANC'; struct.pack_into('<IIH', c, 4, seq, 7, 3 | l << 2); struct.pack_into('<Q', c, 16, 500 + int(tt*1e6))
            struct.pack_into('<3f4f3f3f', c, 24, .2*(2*l - 1), 1.2, -.3, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0); c[78] = c[79] = 128; s.sendto(c, quem)
t.join()
json.dump(dict(quadros=quadros, envios=envios, giros=giros), open(pasta + '/quest.json', 'w'))
print('quest falso:', len(quadros), 'quadros anunciados,', len(envios), 'imagens recebidas')

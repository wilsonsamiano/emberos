#!/usr/bin/env python3
"""A stand-in RetroAchievements server for testing ember-cheevos and the
Achievements page without an account (the real one can't be reached from CI).

  python3 tools/ra-mock-server.py 8099
  EMBER_RA_HOST=http://127.0.0.1:8099 ember-cheevos retroarch.cfg 3 game.sfc out.txt status badges/

Login: any user, password "pw" (token "TOK"). Every game is the same made-up
12-achievement list; UNKNOWN=1 makes every game unknown. Badges are plain
colour squares made on the fly.
"""
import struct, zlib, colorsys
def png(rgb):
    w = h = 64
    raw = b''.join(b'\x00' + bytes(rgb) * w for _ in range(h))
    def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw)) + ch(b'IEND', b'')
import json, sys, os
from http.server import HTTPServer, BaseHTTPRequestHandler
from urllib.parse import parse_qs
NAMES=[("First Steps","Clear the first stage",5,0),("Coin Collector","Collect 100 coins in one stage without taking damage",10,0),("Secret Exit","Find the hidden exit in the Forest of Illusion",10,1),("Speed Demon","Finish World 1 in under 3 minutes",25,0),("Halfway There","Beat the castle boss of World 4",10,2),("No Feather","Beat World 2 without using a cape",25,0),("Star Road","Reach Star World",10,2),("Perfectionist","Collect every Dragon Coin in the game",50,1),("The End","Defeat Bowser and save the princess",25,3),("Switch Palace","Press all four switch palaces",10,0),("Yoshi's Friend","Finish a stage riding a blue Yoshi",5,0),("Special Zone","Clear every stage of the Special Zone, including Tubular",50,0)]
class H(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_GET(self):
        name = self.path.rsplit('/', 1)[-1]
        if not name.endswith('.png') or not name[:5].isdigit():
            self.send_response(404); self.end_headers(); return
        i = int(name[:5]) - 100
        d = png((90, 90, 90) if '_lock' in name else tuple(int(x * 255) for x in colorsys.hsv_to_rgb(i / 12, 0.7, 0.95)))
        self.send_response(200); self.send_header('Content-Length', str(len(d))); self.end_headers(); self.wfile.write(d)
    def do_POST(self):
        q={k:v[0] for k,v in parse_qs(self.rfile.read(int(self.headers['Content-Length'])).decode()).items()}
        print(json.dumps({k: v for k, v in q.items() if k not in ('p', 't')}), flush=True)
        r=q.get('r'); host=f"http://127.0.0.1:{self.server.server_port}"
        if r not in ('login2','gameid') and q.get('t')!='TOK':
            out={"Success":False,"Error":"Invalid token","Code":"invalid_credentials","Status":401}
        elif r=='login2':
            out={"Success":True,"User":q['u'],"Token":"TOK","Score":10,"SoftcoreScore":0,"Messages":0} if q.get('p')=='pw' or q.get('t')=='TOK' else {"Success":False,"Error":"Invalid User/Password combination. Please try again","Code":"invalid_credentials","Status":401}
        elif r=='gameid':
            out={"Success":True,"GameID":228 if q['m']!='0'*32 and os.environ.get('UNKNOWN')!='1' else 0}
        elif r=='achievementsets':
            ach=[{"ID":1000+i,"MemAddr":"0xH0001=1","Title":t,"Description":d,"Points":p,"Author":"x","Modified":1,"Created":1,"BadgeName":f"{100+i:05d}","Flags":3,"Type":[None,"missable","progression","win_condition"][ty],"Rarity":[61.2,30.5,8.1,2.4,40.0,3.3,22.0,1.1,18.9,12.0,25.0,0.8][i],"RarityHardcore":1.0,"BadgeURL":f"{host}/Badge/{100+i:05d}.png","BadgeLockedURL":f"{host}/Badge/{100+i:05d}_lock.png"} for i,(t,d,p,ty) in enumerate(NAMES)]
            ach.append({"ID":101000001,"MemAddr":"","Title":"Unknown Emulator","Description":"x","Points":0,"Author":"","Modified":1,"Created":1,"BadgeName":"00000","Flags":3,"Type":None,"Rarity":0,"RarityHardcore":0,"BadgeURL":"","BadgeLockedURL":""})
            out={"Success":True,"GameId":228,"Title":"Super Mario World","ImageIconUrl":"","RichPresenceGameId":228,"RichPresencePatch":"","ConsoleId":3,"Sets":[{"Title":"Super Mario World","Type":"core","AchievementSetId":1,"GameId":228,"ImageIconUrl":"","Achievements":ach,"Leaderboards":[]}]}
        elif r=='unlocks':
            out={"Success":True,"GameID":228,"HardcoreMode":q['h']=='1',"UserUnlocks":[1000,1003,1008] if q['h']=='1' else [1000,1001,1003,1004,1008,101000001]}
        else: out={"Success":False,"Error":"Unknown request"}
        d=json.dumps(out).encode(); self.send_response(200); self.send_header('Content-Type','application/json'); self.send_header('Content-Length',str(len(d))); self.end_headers(); self.wfile.write(d)
HTTPServer(('127.0.0.1',int(sys.argv[1])),H).serve_forever()

"""AetherForge stdio MCP. Every request calls the C++ core with pipe-only binary input and output."""
import base64
import binascii
import json
import math
from pathlib import Path
import subprocess
import sys

versions=("2025-11-25","2025-06-18","2025-03-26","2024-11-05")
binary=Path(sys.argv[1]).resolve() if len(sys.argv)==2 else None
if not binary or not binary.is_file():
    raise SystemExit("Pass the absolute path of the local af_agent executable")
views=("front","angle","side","back","wire","clay","none")
kind={"type":"string","enum":["character","monster"]}
seed={"type":"string","pattern":"^[0-9]{1,20}$","description":"Unsigned 64-bit decimal seed, passed as text to preserve its low bits."}
packet={"type":"string","maxLength":43692,"description":"Base64-encoded AFG or AFT v2 packet, at most 32767 decoded bytes."}
view={"type":"string","enum":list(views),"default":"front"}
include={"type":"boolean","default":False}
def tool(name,description,properties,required):
    return {"name":"aetherforge_"+name,"description":description,
            "inputSchema":{"type":"object","properties":properties,"required":required,"additionalProperties":False},
            "annotations":{"readOnlyHint":True,"destructiveHint":False,"idempotentHint":True,"openWorldHint":False}}
tools=[
    tool("courier","Render the A02 head. Inspect bare first, then hair with the same seed. Returns topology and an optional image.",
         {"stage":{"type":"string","enum":["bare","hair"]},"view":view,"seed":seed,
          "length":{"type":"number","minimum":.65,"maximum":1.28,"default":1},
          "tier":{"type":"string","enum":["250k","full"]},"includeRecipe":include},["stage"]),
    tool("inspect","Check a character or monster AFG mesh recipe. No paths, scripts or network URLs are accepted.",
         {"kind":kind,"recipe":packet,"view":view},["kind","recipe"]),
    tool("surface","Check a character clasp or monster carapace material and return a 512 px albedo proof.",
         {"kind":kind,"seed":seed,"recipe":packet,"includeRecipe":include},["kind"])
]
def strict_args(schema,a):
    if not isinstance(a,dict) or set(a)-set(schema["properties"]) or set(schema["required"])-set(a):
        raise ValueError("Unexpected or missing fields. Check tools/list.")
    for key,x in a.items():
        d=schema["properties"][key]
        if d["type"]=="string" and (type(x) is not str or len(x)>d.get("maxLength",32)):
            raise ValueError(key+" must be a short string")
        if d["type"]=="boolean" and type(x) is not bool:
            raise ValueError(key+" must be boolean")
        if d["type"]=="number" and (type(x) not in (float,int) or not math.isfinite(x) or not d["minimum"]<=x<=d["maximum"]):
            raise ValueError(key+" is outside its allowed range")
        if "enum" in d and x not in d["enum"]:
            raise ValueError(key+" must be one of "+", ".join(d["enum"]))
    if "seed" in a:
        x=a["seed"]
        if not 1<=len(x)<=20 or not x.isascii() or not x.isdecimal() or int(x)>=2**64:
            raise ValueError("Use a decimal seed in [0, 18446744073709551615]")
def call(name,a):
    desc=next((t for t in tools if t["name"]==name),None)
    if not desc:raise ValueError("Unknown AetherForge tool")
    strict_args(desc["inputSchema"],a)
    payload=base64.b64decode(a.get("recipe",""),validate=True)
    if len(payload)>=32768 or ("recipe" in a and not payload):raise ValueError("Invalid packet length")
    args=[str(binary),name.removeprefix("aetherforge_"),a.get("kind","character"),a.get("seed","9968540799781137457"),
          a.get("tier","full"),a.get("view","front"),str(a.get("length",1)),a.get("stage","bare")]
    out=subprocess.run(args,input=payload,capture_output=True,timeout=30,check=False)
    if out.returncode:raise ValueError("C++ rejected this request. Check the asset type, recipe version, size and geometry.")
    header,content=out.stdout.split(b"\n",1)
    report=json.loads(header)
    n=report["recipeBytes"]
    if n<=0 or n>=32768 or len(content)<n:raise ValueError("Invalid engine response")
    if a.get("includeRecipe"):report["recipe"]=base64.b64encode(content[:n]).decode()
    blocks=[{"type":"text","text":json.dumps(report,separators=(",",":"))}]
    if len(content)>n:
        blocks.append({"type":"image","mimeType":"image/png","data":base64.b64encode(content[n:]).decode()})
    return {"content":blocks,"isError":not report.get("closed",True)}
def respond(req):
    if not isinstance(req,dict) or req.get("jsonrpc")!="2.0" or not isinstance(req.get("method"),str):
        return {"jsonrpc":"2.0","id":None,"error":{"code":-32600,"message":"Invalid JSON-RPC request"}}
    if "id" not in req:return None
    res={"jsonrpc":"2.0","id":req["id"]}
    method=req["method"]
    p=req.get("params",{})
    if not isinstance(p,dict):
        res["error"]={"code":-32602,"message":"Expected an object in params"}
    elif method=="initialize":
        v=p.get("protocolVersion")
        res["result"]={"protocolVersion":v if v in versions else versions[0],"capabilities":{"tools":{"listChanged":False}},
                       "serverInfo":{"name":"aetherforge","version":"1.0.0"}}
    elif method=="ping":res["result"]={}
    elif method=="tools/list":res["result"]={"tools":tools}
    elif method=="tools/call":
        try:res["result"]=call(p.get("name"),p.get("arguments",{}))
        except (ValueError,binascii.Error,subprocess.TimeoutExpired,OverflowError,OSError) as exc:
            res["result"]={"content":[{"type":"text","text":str(exc)}],"isError":True}
    else:res["error"]={"code":-32601,"message":"Method not found"}
    return res
def run():
    for line in sys.stdin.buffer:
        try:
            if len(line)>65536:raise ValueError("request too long")
            res=respond(json.loads(line))
        except (ValueError,RecursionError):
            res={"jsonrpc":"2.0","id":None,"error":{"code":-32700,"message":"Invalid or oversized JSON-RPC message"}}
        if res is not None:print(json.dumps(res,separators=(",",":")),flush=True)
if __name__=="__main__":run()

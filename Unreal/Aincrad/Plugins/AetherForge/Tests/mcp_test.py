import subprocess,sys,base64,json
p=subprocess.Popen([sys.executable,sys.argv[1],sys.argv[2]],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True)
counter=0
def req(method,**kw):
    global counter
    counter+=1
    p.stdin.write(json.dumps(dict(jsonrpc="2.0",id=counter,method=method,params=kw))+"\n");p.stdin.flush()
    result=json.loads(p.stdout.readline())
    assert result["id"]==counter and "result" in result,result
    return result["result"]
def call(tool,fail=False,**kw):
    out=req("tools/call",name="aetherforge_"+tool,arguments=kw)
    assert out["isError"]==fail,out["content"][0]["text"][:120]
    if fail:return
    if len(out["content"])>1:assert base64.b64decode(out["content"][1]["data"])[:8]==b"\x89PNG\r\n\x1a\n"
    return json.loads(out["content"][0]["text"])
try:
    assert req("initialize",protocolVersion="2025-11-25")["capabilities"]["tools"] is not None
    assert len(req("tools/list")["tools"])==3
    assert req("ping")=={}
    a=call("courier",stage="bare",view="front");assert a["closed"]
    b=call("courier",stage="hair",tier="250k",view="wire",includeRecipe=True);assert b["triangles"]>=250000
    assert b["digest"]==call("inspect",kind="character",recipe=b["recipe"],view="none")["digest"]
    call("inspect",True,kind="monster",recipe=b["recipe"])
    for k in ["monster","character"]:
        assert call("surface",kind=k,seed="18446744073709551615")["pbrValid"]
    call("surface",True,kind="terrain")
    call("courier",True,stage="bare",seed="18446744073709551616")
    call("courier",True,stage="hair",length=5)
    call("inspect",True,kind="monster",recipe="???")
    call("courier",True,stage="hair",path="/tmp/ignored")
    print("MCP PASS",counter,"requests")
finally:
    p.stdin.close();p.wait(timeout=10)

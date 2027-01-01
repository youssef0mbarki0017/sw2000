#!/usr/bin/env python3
"""PC-side adapter for an explicitly configured local OpenAI-compatible chat endpoint.
No discovery, no API-key persistence, no automatic transmission of watch data.
"""
import argparse, json, os, urllib.request, urllib.parse

def ask(endpoint,model,prompt,key=None,timeout=20):
    url=urllib.parse.urlsplit(endpoint)
    if url.scheme not in ("http","https") or url.hostname not in ("localhost","127.0.0.1","::1") or url.username or url.password or url.fragment:
        raise ValueError("Use an explicit local HTTP(S) endpoint only")
    if not (0<len(prompt)<=512 and model):
        raise ValueError("Provide a model and a prompt up to 512 characters")
    class NoRedirect(urllib.request.HTTPRedirectHandler):
        def redirect_request(self,*args,**kw): raise ValueError("Redirect refused")
    opener=urllib.request.build_opener(urllib.request.ProxyHandler({}),NoRedirect())
    headers={"Content-Type":"application/json"}
    if key:headers["Authorization"]="Bearer "+key
    body=json.dumps({"model":model,"messages":[{"role":"user","content":prompt}],"max_tokens":80,"stream":False}).encode()
    req=urllib.request.Request(endpoint,data=body,headers=headers,method="POST")
    with opener.open(req,timeout=timeout) as response:
        data=response.read(65537)
        if len(data)>65536:raise ValueError("Reply too large")
    value=json.loads(data)["choices"][0]["message"]["content"]
    if not isinstance(value,str):raise ValueError("Invalid reply")
    return " ".join(value.split())[:240]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--endpoint",required=True);p.add_argument("--model",required=True);p.add_argument("prompt")
    a=p.parse_args()
    print(ask(a.endpoint,a.model,a.prompt,os.getenv("HERMES_API_KEY")))
if __name__=="__main__":main()

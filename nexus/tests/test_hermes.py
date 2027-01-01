import http.server, threading, json, unittest, sys, pathlib
sys.path.insert(0,str(pathlib.Path(__file__).parents[1]/"tools"))
from hermes_client import ask
class Handler(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        body=json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if body["model"]!="mock" or self.headers.get("Authorization")!="Bearer test": self.send_error(400);return
        self.send_response(200);self.end_headers();self.wfile.write(b'{"choices":[{"message":{"content":"Hello from a mock server"}}]}')
    def log_message(self,*a):pass
class Test(unittest.TestCase):
    def test_local(self):
        with http.server.HTTPServer(("127.0.0.1",0),Handler) as server:
            t=threading.Thread(target=server.handle_request);t.start()
            try:self.assertEqual(ask(f"http://127.0.0.1:{server.server_port}/v1/chat/completions","mock","Hello","test",2),"Hello from a mock server")
            finally:t.join(3)
    def test_remote_rejected(self):
        with self.assertRaises(ValueError):ask("https://example.com","mock","hello")

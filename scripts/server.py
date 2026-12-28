# Copyright The Phorepoc Authors
# SPDX-License-Identifier: AGPL-3.0-only
#
# server.py -- the servers for qtnettest, in a container of the port (server.sh): HTTP 18080, HTTPS 18443 with a certificate of a test
# authority made here (out/net/ca.crt), echo over TCP and UDP 18007
import hashlib
import http.server
import os
import shutil
import socket
import socketserver
import ssl
import subprocess
import threading

D = "/q/out/net"
os.makedirs(D, exist_ok=True)


def sh(*a):
    subprocess.run(a, check=True, capture_output=True)


sh("openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "3650", "-subj", "/CN=Qt port test authority", "-keyout", "/tmp/ca.key",
   "-out", D + "/ca.crt", "-addext", "keyUsage=critical,keyCertSign", "-addext", "basicConstraints=critical,CA:TRUE")
sh("openssl", "req", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-subj", "/CN=test server", "-keyout", "/tmp/s.key", "-out", "/tmp/s.csr")
open("/tmp/ext", "w").write("subjectAltName=IP:10.0.2.2,DNS:server.test\nextendedKeyUsage=serverAuth\n")
os.makedirs("/q/out/root/net", exist_ok=True)
shutil.copy(D + "/ca.crt", "/q/out/root/net/ca.crt")        # onto the disk of the VM: start the servers before vm.sh start
sh("openssl", "x509", "-req", "-in", "/tmp/s.csr", "-CA", D + "/ca.crt", "-CAkey", "/tmp/ca.key", "-CAcreateserial", "-days", "365", "-extfile", "/tmp/ext", "-out", "/tmp/s.crt")

BIG = bytes(i * 7 % 251 for i in range(4 << 20))


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def answer(self, code, body, *headers):
        self.send_response(code)
        for k, v in headers:
            self.send_header(k, v)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def do_GET(self):
        if self.path == "/big":
            self.answer(200, BIG, ("X-Sum", hashlib.sha256(BIG).hexdigest()))
        elif self.path == "/redirect":
            self.answer(302, b"", ("Location", "/hello"))
        elif self.path.startswith("/hello"):
            self.answer(200, b"hello " + self.path[6:].encode(), ("Content-Type", "text/plain"))
        elif self.path == "/chunked":
            self.send_response(200)
            self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            for i in range(10):
                b = b"%d," % i * 100
                self.wfile.write(b"%x\r\n%s\r\n" % (len(b), b))
            self.wfile.write(b"0\r\n\r\n")
        else:
            self.answer(404, b"no")

    def do_POST(self):
        b = self.rfile.read(int(self.headers["Content-Length"]))
        self.answer(200, hashlib.sha256(b).hexdigest().encode())

    def log_message(self, f, *a):
        print(self.client_address[0], self.connection.__class__.__name__, getattr(self.connection, "version", lambda: "")(), f % a, flush=True)


class S(http.server.ThreadingHTTPServer):
    request_queue_size = 64

    def __init__(self, port, context=None):
        super().__init__(("0.0.0.0", port), H)
        self.context = context

    def finish_request(self, request, client):
        if self.context:
            request = self.context.wrap_socket(request, server_side=True)
        super().finish_request(request, client)

    def handle_error(self, request, client):
        import sys
        print("error", client, repr(sys.exc_info()[1]), flush=True)


class Echo(socketserver.BaseRequestHandler):
    def handle(self):
        while b := self.request.recv(65536):
            self.request.sendall(b)


class Tcp(socketserver.ThreadingTCPServer):
    allow_reuse_address = daemon_threads = True


def udp():
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind(("0.0.0.0", 18007))
    while True:
        b, a = s.recvfrom(65536)
        s.sendto(b[::-1], a)


c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
c.load_cert_chain("/tmp/s.crt", "/tmp/s.key")
for s in (S(18080), S(18443, c), Tcp(("0.0.0.0", 18007), Echo)):
    threading.Thread(target=s.serve_forever, daemon=True).start()
print("up", flush=True)
udp()

#!/usr/bin/env python3
"""Credential-free local tests of the exact added transport policy helper."""
import base64, hashlib, http.server, pathlib, shlex, ssl, subprocess, sys, tempfile, threading
if len(sys.argv) != 2:
    raise SystemExit("Usage: test_transport.py PATCHED_SDK_SOURCE")
HERE = pathlib.Path(sys.argv[1]).resolve(strict=True)

def run(*args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)

with tempfile.TemporaryDirectory(prefix='drivefish-tls-test-') as temp:
    d = pathlib.Path(temp)
    def openssl(*args):
        run('openssl', *args, cwd=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    openssl('req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=Test CA','-addext','basicConstraints=critical,CA:TRUE','-addext','keyUsage=critical,keyCertSign,cRLSign','-keyout','ca.key','-out','ca.pem')
    openssl('req','-new','-newkey','rsa:2048','-nodes','-subj','/CN=localhost','-keyout','server.key','-out','server.csr')
    (d/'extensions').write_text('subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\n')
    openssl('x509','-req','-in','server.csr','-CA','ca.pem','-CAkey','ca.key','-CAcreateserial','-days','1','-extfile','extensions','-out','server.pem')
    openssl('req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=Other CA','-keyout','other.key','-out','other.pem')
    pub = subprocess.check_output(['openssl','pkey','-in',str(d/'server.key'),'-pubout','-outform','DER'])
    pin = 'sha256//' + base64.b64encode(hashlib.sha256(pub).digest()).decode()
    wrong = 'sha256//' + base64.b64encode(b'\0'*32).decode()
    (d/'probe.cpp').write_text(r'''#include "drivefish_tls_policy.h"
#include <cstdio>
#include <cstring>
static size_t discard(char*, size_t a, size_t b, void*) {return a*b;}
int main(int argc,char** argv) {
    if (argc != 6) return 99;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 99;
    CURL* c = curl_easy_init(); if(!c) return 99;
    const char* p = std::strcmp(argv[3],"-") ? argv[3] : nullptr;
    if (!drivefish::configureHttps(c,p,argv[4][0]=='1',argv[5][0]=='1')) {curl_easy_cleanup(c);curl_global_cleanup();return 97;}
    if (curl_easy_setopt(c,CURLOPT_URL,argv[1]) != CURLE_OK ||
        curl_easy_setopt(c,CURLOPT_CAINFO,argv[2]) != CURLE_OK ||
        curl_easy_setopt(c,CURLOPT_PROXY,"") != CURLE_OK ||
        curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,discard) != CURLE_OK ||
        curl_easy_setopt(c,CURLOPT_TIMEOUT_MS,5000L) != CURLE_OK) return 99;
    auto result = curl_easy_perform(c); curl_easy_cleanup(c);curl_global_cleanup();return int(result);
}''')
    flags = shlex.split(subprocess.check_output(['pkg-config','--cflags','--libs','libcurl'],text=True))
    run('c++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(HERE/'src/posix'),str(d/'probe.cpp'),'-o',str(d/'probe'),*flags)
    class Handler(http.server.BaseHTTPRequestHandler):
        count = 0
        def do_GET(self):
            Handler.count += 1
            self.send_response(200); self.send_header('Content-Length','7'); self.end_headers(); self.wfile.write(b'fixture')
        def log_message(self,*args): pass
    class FixtureServer(http.server.HTTPServer):
        def handle_error(self, request, client_address):
            # Certificate rejection can close the socket during TLS shutdown.
            import sys
            if not isinstance(sys.exc_info()[1], (BrokenPipeError, ConnectionResetError, ssl.SSLError)):
                super().handle_error(request, client_address)
    server = FixtureServer(('127.0.0.1',0), Handler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(str(d/'server.pem'),str(d/'server.key'))
    server.socket = ctx.wrap_socket(server.socket,server_side=True)
    thread = threading.Thread(target=server.serve_forever,daemon=True); thread.start()
    port=server.server_port
    good=f'https://localhost:{port}/'
    cases = [
        ('trusted CA + matching pin',good,'ca.pem',pin,'1','0',0),
        ('known pin on unmarked request',good,'ca.pem',pin,'0','0',0),
        ('trusted CA, no pin required',good,'ca.pem','-','0','0',0),
        ('wrong pin',good,'ca.pem',wrong,'1','0',90),
        ('wrong pin on unmarked request',good,'ca.pem',wrong,'0','0',90),
        ('untrusted CA with matching pin',good,'other.pem',pin,'1','0',60),
        ('hostname mismatch with matching pin',f'https://127.0.0.1:{port}/','ca.pem',pin,'1','0',60),
        ('protected request with missing pin',good,'ca.pem','-','1','0',97),
        ('disabled pinning',good,'ca.pem',pin,'1','1',97),
        ('plaintext HTTP',f'http://localhost:{port}/','ca.pem','-','0','0',1),
    ]
    # 90 = CURL_PINNEDPUBKEYNOTMATCH; 97 = local policy setup rejection.
    # Count HTTP requests to verify that failures never reach the application.
    try:
        for name,url,ca,p,required,disabled,expected in cases:
            before=Handler.count
            result=subprocess.run([str(d/'probe'),url,str(d/ca),p,required,disabled],timeout=8).returncode
            assert result == expected,(name,result,expected)
            assert Handler.count-before == int(expected==0),(name,Handler.count-before)
            print('PASS:',name)
    finally:
        server.shutdown();server.server_close();thread.join()

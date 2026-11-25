"""Generate project-local copies of the pinned core's web-server templates."""
import shutil
from pathlib import Path
Import("env")
core=Path(env.PioPlatform().get_package_dir("framework-arduinoespressif8266"))
src=core/"libraries/ESP8266WebServer/src"
dest=Path(env.subst("$BUILD_DIR"))/"http_headers"
dest.mkdir(parents=True,exist_ok=True)
package=dest/"private_web"
shutil.copytree(src,package,dirs_exist_ok=True)
parser=package/"Parsing-impl.h"
s=parser.read_text()
def replace(before,after):
    global s
    if s.count(before)!=1:
        raise RuntimeError("Review the web parser changes for this Arduino core")
    s=s.replace(before,after)
replace("_currentHeaders[i].value.clear();",'_currentHeaders[i].value = "";')
# The application accepts small form posts and at most 4096 bytes of binary
# per firmware block. It has no multipart routes.
replace("    String plainBuf;", """    if (isForm || contentLength > 4096) {
      send(413);
      return CLIENT_MUST_STOP;
    }
    String plainBuf;""")
parser.write_text(s)

# Replying to a client that has already gone away must not stall the main loop.
# The core waits for the *source* stream's 1 s default timeout on every header,
# body and chunk write to a dead socket (availableForWrite() stays 0), and sends
# the body even after the header failed. /history streams up to 100 chunks.
# Stop a response at its first failed or impossible write and drop the client.
# Handlers act before replying, so commands never depend on the reply.
def patch(path, edits):
    text = path.read_text()
    for before, after in edits:
        if text.count(before) != 1:
            raise RuntimeError(f"Review the web server response changes for this Arduino core: {path.name}")
        text = text.replace(before, after)
    path.write_text(text)

patch(package/"ESP8266WebServer.h", [
    ("#define HTTP_MAX_SEND_WAIT 5000 //ms to wait for data chunk to be ACKed",
     "#define HTTP_MAX_SEND_WAIT 500 //ms without write progress before a response is abandoned"),
    ("  bool             _chunked = false;",
     "  bool             _chunked = false;\n  bool             _responseFailed = false;"),
])
patch(package/"ESP8266WebServer-impl.h", [
    ("          _handleRequest();\n          /* fallthrough */",
     "          _handleRequest();\n          if (_responseFailed) _currentClient.stop();\n          /* fallthrough */"),
    ("void ESP8266WebServerTemplate<ServerType>::_handleRequest() {\n  bool handled = false;",
     "void ESP8266WebServerTemplate<ServerType>::_handleRequest() {\n  _responseFailed = false;\n  bool handled = false;"),
    ("""  _prepareHeader(header, code, content_type, content_length);
  size_t sent = StreamConstPtr(header).sendAll(&_currentClient);
  if (sent != header.length())
      DBGWS("HTTPServer: error: sent %zd on %u bytes\\n", sent, header.length());
  if (content_length)""",
     """  _prepareHeader(header, code, content_type, content_length);
  // connected() is false once the core considers the socket unwritable
  // (no pcb, CLOSE_WAIT or CLOSING).
  if (_responseFailed || !_currentClient.connected()) { _responseFailed = true; _chunked = false; return; }
  size_t sent = StreamConstPtr(header).sendAll(&_currentClient, HTTP_MAX_SEND_WAIT);
  if (sent != header.length()) {
      DBGWS("HTTPServer: error: sent %zd on %u bytes\\n", sent, header.length());
      _responseFailed = true; _chunked = false; return;
  }
  if (content_length)"""),
    ("""  if(_chunked) {
    _currentClient.printf("%zx\\r\\n", content_length);
  }
  ssize_t sent = content->sendSize(&_currentClient, content_length);
  if (sent != content_length)
  {
    DBGWS("HTTPServer: error: short send after timeout (%zu < %zu)\\n", sent, content_length);
  }
  if(_chunked) {
    _currentClient.printf_P(PSTR("\\r\\n"));
    if (content_length == 0) {""",
     """  if (_responseFailed || !_currentClient.connected()) { _responseFailed = true; _chunked = false; return; }
  if(_chunked) {
    char chunkSize[20];
    const int n = snprintf(chunkSize, sizeof(chunkSize), "%zx\\r\\n", (size_t)content_length);
    if (n <= 0 || _currentClient.write((const uint8_t*)chunkSize, n) != (size_t)n) {
      _responseFailed = true; _chunked = false; return;
    }
  }
  ssize_t sent = content->sendSize(&_currentClient, content_length, HTTP_MAX_SEND_WAIT);
  if (sent != content_length)
  {
    DBGWS("HTTPServer: error: short send after timeout (%zu < %zu)\\n", sent, content_length);
    _responseFailed = true; _chunked = false; return;
  }
  if(_chunked) {
    if (_currentClient.write((const uint8_t*)"\\r\\n", 2) != 2) { _responseFailed = true; _chunked = false; return; }
    if (content_length == 0) {"""),
])
env.Append(CPPPATH=[str(dest)])

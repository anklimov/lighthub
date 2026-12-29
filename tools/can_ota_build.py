"""Adapt ArduinoOTA's synchronous callback in a build-local copy only."""
Import("env")
from pathlib import Path


def deferred_http(env, node):
    source = Path(node.srcnode().get_abspath())
    text = source.read_text()
    # WiFiOTA normally closes the client for every nonzero handler result.
    # Code 2 transfers ownership to the CAN upload poller.
    changes = [
        ("if (retCode == 1)", "if (retCode == 2) return;\n      if (retCode == 1)"),
        ("long contentLength = -1;", '''long contentLength = -1;
    bool canPost = request.startsWith("POST /api/v1/can/");
    bool badBody = false, haveLength = false, binaryBody = false;'''),
        ('if (header.startsWith(F("Content-Length: "))) {', '''
      if (canPost && header.length()) {
        int colon = header.indexOf(':');
        if (colon < 1 || header[colon-1] <= ' ') badBody = true;
        String field = header.substring(0, colon);
        field.toLowerCase();
        if (field == "transfer-encoding" || field == "content-encoding" ||
            field == "expect") badBody = true;
        if (field == "content-type") {
          String type = header.substring(colon + 1);
          type.trim();
          type.toLowerCase();
          if (binaryBody || type != "application/octet-stream") badBody = true;
          binaryBody = true;
        }
        if (field == "content-length") {
          String value = header.substring(colon + 1);
          value.trim();
          if (haveLength || !value.length() || value.length() > 6) badBody = true;
          haveLength = true;
          for (unsigned i = 0; i < value.length(); ++i)
            if (value[i] < '0' || value[i] > '9') badBody = true;
          contentLength = value.toInt();
          continue;
        }
      }
      if (header.startsWith(F("Content-Length: "))) {'''),
        ("// Check custom handler", '''
    if (method == HTTP_POST && request.startsWith("/api/v1/can/") &&
        (badBody || !haveLength || !binaryBody)) contentLength = -1;
    // Check custom handler'''),
    ]
    for before, after in changes:
        if text.count(before) != 1:
            raise RuntimeError("Review ArduinoOTA HTTP adapter for " + str(source))
        text = text.replace(before, after)
    text += '\nvoid lightHubDeferredHttpV1() {}\n'
    dest = Path(env.subst("$BUILD_DIR")) / "can_http" / "WiFiOTA.cpp"
    dest.parent.mkdir(parents=True, exist_ok=True)
    if not dest.exists() or dest.read_text() != text:
        dest.write_text(text)
    return env.File(str(dest))


env.AddBuildMiddleware(deferred_http, "*/ArduinoOTA/src/WiFiOTA.cpp")

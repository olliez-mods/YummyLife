# OpenSSL ignores SSL_CERT_FILE inside a phone app, so httplib loads the file itself.
# Used by android/build.sh and ios/build.sh.
import sys
p = sys.argv[1]
s = open(p, newline='').read()
mark = '#elif defined(MOBILE)'
older = '#elif defined(__ANDROID__)\n      auto certs'
if older in s:
    s = s.replace(older, mark + '\n      auto certs')
elif mark not in s:
    old = '#endif // _WIN32\n      if (!loaded) { SSL_CTX_set_default_verify_paths(ctx_); }'
    if s.count(old) != 1: sys.exit('httplib.h changed, patch its load_certs by hand')
    s = s.replace(old, mark + '\n      auto certs = getenv("SSL_CERT_FILE");\n'
                  '      loaded = certs && SSL_CTX_load_verify_locations(ctx_, certs, nullptr);\n' + old)
else:
    sys.exit()
open(p, 'w', newline='').write(s)
print('patched httplib.h for phone certificates')

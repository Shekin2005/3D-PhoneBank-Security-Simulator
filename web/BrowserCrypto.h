#pragma once
#include <emscripten.h>
EM_JS(int, BrowserRandom, (unsigned char* dst, int size), {
    crypto.getRandomValues(HEAPU8.subarray(dst, dst + size));
    return 1;
});
EM_ASYNC_JS(int, BrowserHash, (const char* password, int length, const char* salt, int saltLength, unsigned char* out), {
    const data = HEAPU8.slice(password, password + length);
    const saltBytes = HEAPU8.slice(salt, salt + saltLength);
    const key = await crypto.subtle.importKey('raw', data, 'PBKDF2', false, ['deriveBits']);
    const bits = await crypto.subtle.deriveBits({name:'PBKDF2', salt:saltBytes, iterations:210000, hash:'SHA-256'}, key, 256);
    HEAPU8.set(new Uint8Array(bits), out);
    return 1;
});

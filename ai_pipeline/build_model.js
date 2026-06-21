const fs = require('fs');

(async () => {
    console.log("Fetching EN...");
    const enRes = await fetch("https://raw.githubusercontent.com/first20hours/google-10000-english/master/google-10000-english-no-swears.txt");
    const enText = await enRes.text();
    const enWordsList = enText.split('\n').map(w => w.trim()).filter(w => w.length >= 2);
    
    let en = { corpus: enWordsList.join(' '), wordsCount: {} };
    enWordsList.forEach((w, i) => en.wordsCount[w] = 10000 - i);

    console.log("Fetching AR...");
    const arRes = await fetch("https://raw.githubusercontent.com/hermitdave/FrequencyWords/master/content/2016/ar/ar_50k.txt");
    const arText = await arRes.text();
    const arWordsList = arText.split('\n')
        .map(line => line.split(' ')[0].trim())
        .filter(w => /^[\u0621-\u064A]{2,15}$/.test(w));
    
    let ar = { corpus: arWordsList.join(' '), wordsCount: {} };
    arWordsList.forEach((w, i) => ar.wordsCount[w] = 50000 - i);

    console.log("Building Trigrams...");
    
    function charToIndex(c) {
        if (c >= 'a' && c <= 'z') return c.charCodeAt(0) - 97 + 1;
        if (c >= '\u0621' && c <= '\u064A') return c.charCodeAt(0) - 0x0621 + 27;
        if (c === ' ') return 0;
        return 63;
    }

    const enTrigrams = new Int32Array(262144);
    const arTrigrams = new Int32Array(262144);
    
    function getTrigrams(text, arr) {
        text = text.replace(/[^a-z\u0621-\u064A\s]/g, ' ').replace(/\s+/g, ' ');
        for (let i = 0; i < text.length - 2; i++) {
            let i1 = charToIndex(text[i]);
            let i2 = charToIndex(text[i+1]);
            let i3 = charToIndex(text[i+2]);
            if (i1 === 63 || i2 === 63 || i3 === 63) continue;
            let idx = (i1 << 12) | (i2 << 6) | i3;
            arr[idx]++;
        }
    }
    
    getTrigrams(en.corpus, enTrigrams);
    getTrigrams(ar.corpus, arTrigrams);
    
    let totalEn = 1, totalAr = 1;
    for(let i=0; i<262144; i++) { totalEn += enTrigrams[i]; totalAr += arTrigrams[i]; }
    
    const trigramScores = new Int8Array(262144);
    for(let i=0; i<262144; i++) {
        if (enTrigrams[i] === 0 && arTrigrams[i] === 0) continue;
        let pEn = (enTrigrams[i] + 0.1) / totalEn;
        let pAr = (arTrigrams[i] + 0.1) / totalAr;
        let score = Math.log(pAr / pEn) * 10;
        trigramScores[i] = Math.max(-127, Math.min(127, Math.round(score)));
    }
    
    console.log("Building Bloom Filters...");
    function fnv1a(word) {
        let h = 2166136261 >>> 0;
        for (let i = 0; i < word.length; i++) {
            h ^= word.charCodeAt(i);
            h = Math.imul(h, 16777619) >>> 0;
        }
        return h;
    }
    function djb2(word) {
        let h = 5381 >>> 0;
        for (let i = 0; i < word.length; i++) {
            h = (((h << 5) >>> 0) + h + word.charCodeAt(i)) >>> 0;
        }
        return h;
    }

    const BLOOM_SIZE_BYTES = 65536; // 64 KB = 524288 bits
    const BLOOM_SIZE_BITS = 524288;
    const bloomEn = new Uint8Array(BLOOM_SIZE_BYTES);
    const bloomAr = new Uint8Array(BLOOM_SIZE_BYTES);
    
    function addToBloom(bloomArray, word) {
        let h1 = fnv1a(word);
        let h2 = djb2(word);
        for (let i = 0; i < 3; i++) {
            let idx = (h1 + i * h2) % BLOOM_SIZE_BITS;
            bloomArray[Math.floor(idx / 8)] |= (1 << (idx % 8));
        }
    }
    
    const topEn = Object.keys(en.wordsCount).sort((a,b) => en.wordsCount[b] - en.wordsCount[a]).slice(0, 15000);
    const topAr = Object.keys(ar.wordsCount).sort((a,b) => ar.wordsCount[b] - ar.wordsCount[a]).slice(0, 15000);
    
    topEn.forEach(w => addToBloom(bloomEn, w));
    topAr.forEach(w => addToBloom(bloomAr, w));
    
    console.log("Writing to dict_data.h...");
    let out = "#pragma once\n#include <stdint.h>\n\n";
    
    out += "const int8_t TRIGRAM_SCORES[262144] = {\n";
    for(let i=0; i<262144; i+=32) {
        let chunk = [];
        for(let j=0; j<32; j++) chunk.push(trigramScores[i+j]);
        out += "    " + chunk.join(", ") + ",\n";
    }
    out += "};\n\n";
    
    out += "const uint8_t BLOOM_EN[" + BLOOM_SIZE_BYTES + "] = {\n";
    for(let i=0; i<BLOOM_SIZE_BYTES; i+=32) {
        let chunk = [];
        for(let j=0; j<32; j++) chunk.push(bloomEn[i+j]);
        out += "    " + chunk.join(", ") + ",\n";
    }
    out += "};\n\n";
    
    out += "const uint8_t BLOOM_AR[" + BLOOM_SIZE_BYTES + "] = {\n";
    for(let i=0; i<BLOOM_SIZE_BYTES; i+=32) {
        let chunk = [];
        for(let j=0; j<32; j++) chunk.push(bloomAr[i+j]);
        out += "    " + chunk.join(", ") + ",\n";
    }
    out += "};\n\n";
    
    fs.writeFileSync("../core_engine/dict_data.h", out);
    console.log("Done!");
})();

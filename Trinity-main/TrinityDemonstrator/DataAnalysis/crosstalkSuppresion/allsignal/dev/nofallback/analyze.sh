#!/bin/bash
# analyze.sh <out folder>  (2026-11-24): summary of noFallbackTest.C output (ev.txt, cmp.txt) -> <out>/summary.txt
# default = current model (fallback 2 -> brightest SIAB), A = AS_TRIGRULE 3 (no fallback, same rules), B = AS_TRIGRULE 4 (no fallback +
# the cell MUSIC's brightest pixel forced as a primary). Quality = mean rms/noise of the pixels non-primary in all three runs (paired).
cd "$(dirname "$(readlink -f "$0")")"; O=$1
awk -v SQ=siab_quadrant.txt '
BEGIN{ while((getline l < SQ) > 0){ split(l, a, " "); quadOf[a[1]] = a[2] } }
function kv(s, k,   i, n, p){ n = split(s, p, " "); for(i = 1; i <= n; i++) if(index(p[i], k"=") == 1) return substr(p[i], length(k) + 2); return "" }
FNR == NR && $1 == "EV" { id = $2" "$3" "$4; run = kv($0, "run"); fb[id, run] = kv($0, "fallback"); sec[run] += kv($0, "sec"); nc[id, run] = kv($0, "notConv");
  kn[id, run] = kv($0, "Kneg"); np[id, run] = kv($0, "nPrim"); K[id, run] = kv($0, "K"); KQ[id, run] = kv($0, "KQ"); ts[id, run] = kv($0, "trigSIAB");
  cb[id] = kv($0, "cellBest"); bA[id] = kv($0, "brightADC"); br[id] = kv($0, "brightest"); next }
$1 == "CMP" { id = $2" "$3" "$4; f = kv($0, "fallbackDefault"); c = (f == 2 ? "fb2" : "fb0"); n[c]++
  dA = kv($0, "maxDiffA") + 0; dB = kv($0, "maxDiffB") + 0; if(dA == 0) idA[c]++; else { exA[c] = exA[c] "\n    " id " maxDiffA " dA " ADC, brightest " bA[id] " ADC, nPrim default/A " np[id, "default"] "/" np[id, "A"] }
  if(dB == 0) idB[c]++; else { mB[c] += dB; if(dB > maxB[c]) maxB[c] = dB; nBd[c]++ }
  b0 = kv($0, "default") + 0; bb = kv($0, "B") + 0; ba = kv($0, "A") + 0; bf = kv($0, "before") + 0; d = bb - b0
  sb[c] += bf; s0[c] += b0; sa[c] += ba; sbB[c] += bb; if(d > 0.02) worseB[c]++; else if(d < -0.02) betterB[c]++; else sameB[c]++
  if(d > worst[c]){ worst[c] = d; worstId[c] = id }
  if(-d > best[c]){ best[c] = -d; bestId[c] = id }
  for(v = 1; v <= 3; v++){ run = (v == 1 ? "default" : v == 2 ? "A" : "B"); if(nc[id, run] > 0) ncE[c, run]++; knS[c, run] += kn[id, run] }
  if(c == "fb2"){ tsB = ts[id, "B"]; kb = K[id, "B"]; m = split(kb, parts, ","); fk = ""
    for(i = 1; i <= m; i++) if(parts[i] ~ /T:/){ split(parts[i], q, ":"); fk = q[2] }
    if(fk != ""){ nf++; if(fk < 0) nfneg++; if(fk > 2 || fk < -2) nfwild++; fks = fks " " fk }
    bs = int(br[id] / 16); same = (quadOf[tsB] == quadOf[bs]); if(same) nsame++; else nother++
    if(same){ ssame0 += b0; ssameB += bb; nsq++ } }
}
END{
  for(c in n){ printf "%s: %d events\n", c, n[c]
    printf "  A (no fallback, same rules): corrected traces identical to default in %d of %d%s\n", idA[c], n[c], exA[c]
    printf "  B (forced cell-MUSIC primary): identical in %d of %d; the other %d differ by up to %.1f ADC (mean of the per-event max %.1f ADC)\n", idB[c], n[c], nBd[c], maxB[c], nBd[c] ? mB[c]/nBd[c] : 0
    printf "  quality, rms/noise of pixels non-primary in all runs (mean over events): before %.4f, default %.4f, A %.4f, B %.4f\n", sb[c]/n[c], s0[c]/n[c], sa[c]/n[c], sbB[c]/n[c]
    printf "  B vs default per event (|change| > 0.02): better %d, same %d, worse %d; largest worse %+.3f (%s), largest better %+.3f (%s)\n", betterB[c], sameB[c], worseB[c], worst[c], worstId[c], -best[c], bestId[c]
    printf "  events with a fit not converged: default %d, A %d, B %d; negative K (SIAB + quadrant fits): default %d, A %d, B %d\n", ncE[c, "default"], ncE[c, "A"], ncE[c, "B"], knS[c, "default"], knS[c, "A"], knS[c, "B"] }
  printf "fb2, B: forced trigger SIAB fitted in %d events; its K_S < 0 in %d, |K_S| > 2 in %d; cell SIAB in the brightest pixel'"'"'s quadrant %d, other quadrant %d\n", nf, nfneg, nfwild, nsame, nother
  if(nsq) printf "  same-quadrant events: quality default %.4f -> B %.4f\n", ssame0/nsq, ssameB/nsq
  printf "CPU s (sum, this machine): default %.0f, A %.0f, B %.0f\n", sec["default"], sec["A"], sec["B"]
  printf "forced K_S values:%s\n", fks
}' $O/ev.txt $O/cmp.txt > $O/summary.txt
cat $O/summary.txt

"""Fit a small spelling channel to licensed Egyptian word pairs. CPU-only.
The positive examples are the existing two non-personal seed files. Negatives
are reachable dictionary candidates, never the user's drafts or history.
"""

import os
import re
import sys
from collections import defaultdict
from functools import lru_cache
from pathlib import Path

# Keep full-batch fitting deterministic across CPU thread counts.
for var in ("OPENBLAS_NUM_THREADS", "OMP_NUM_THREADS", "MKL_NUM_THREADS"):
    os.environ[var] = "1"
import numpy as np  # noqa: E402


def prior(t, a, i, pos):
    initial, final = pos == 0, pos == 2
    if t == "8":
        return 0 if a == "غ" else 2.8
    if t == "2":
        if a == "ق" or (initial and a == "أ") or (final and a == "ء"):
            return 0
        return 0.6 if a != "ا" else 1.0
    if t == "a":
        if initial:
            return 0 if a in ["أ", "ا"] else 3.0
        if final:
            return 0 if a in ["ة", "ا"] else 0.35 if a in ["ى", "ه"] else 1.15
        return 0 if not a else 0.27 if a == "ا" else 2.3
    if t in ("e", "i", "o", "u"):
        if initial:
            return 1.35 if a in ["ي", "و"] else 0
        if not a:
            return 0.65 if final else 0
        if a in ["ي", "و"]:
            return 0 if final else 0.44
        if a in ["ة", "ه"] and final:
            return 0.48
        return 2.5
    if t == "k" and a == "ق":
        return 2.5
    return 0.52 * i


def allowed(t, a, start, end):
    if start and not a:
        return False
    if t in ("ah", "eh", "an") or (t == "o" and a in ["ه", "ا"]) or (t == "e" and a in ["ه", "ة"]):
        return end and not start
    return True


def seeds(root):
    data = {}
    for file in ["egyptian.tsv", "arabizi.tsv"]:
        for row in (root / file).read_text().splitlines():
            if not row or row.startswith("#"):
                continue
            key, goal = row.split("\t")
            k = re.sub(r"(.)\1\1+", r"\1\1", key.lower())
            if goal != "=" and " " not in goal:
                data[k] = goal
    return data


def table(path):
    return {
        key: values for key, *values in (line.split("\t") for line in path.read_text().splitlines())
    }


def paths(key, word, mapping, score):
    # Viterbi alignment under the initial phone costs.
    @lru_cache(None)
    def extend(i, j):
        if i == len(key):
            return (0, ()) if j == len(word) else None
        best = None
        if i == 0 and key[:2] in ("el", "al") and word.startswith("ال"):
            part = extend(2, 2)
            if part:
                best = (1.9 + part[0], part[1] + ("article",))
        longest = 1
        for n in (2, 1):
            if i + n > len(key):
                continue
            token = key[i : i + n]
            if token not in mapping:
                continue
            if token == "an" and j < 3:
                continue
            if token != "an":
                longest = max(n, longest)
            for out in mapping[token]:
                if not allowed(token, out, i == 0, i + n == len(key)) or not word.startswith(
                    out, j
                ):
                    continue
                part = extend(i + n, j + len(out))
                if part is None:
                    continue
                pos = 0 if not i else 2 if i + n == len(key) else 1
                name = (token, out, pos)
                tags = (name,) + (("split",) if n < longest else ())
                value = part[0] + score[name] + (score["split"] if n < longest else 0)
                if not best or value > best[0]:
                    best = (value, part[1] + tags)
        return best

    return extend(0, 0)


def soften(n):
    return n if n < 12 else 12 + (n - 12) * 0.28


def samples(candidates, targets, mapping, score):
    rows = defaultdict(list)
    # The exporter counts each distinct seed spelling once. Retain its
    # multiplicity if two seeds collapse to the same normalized token
    # (7elween and 7elweeen in the pinned lists).
    for line in candidates.read_text().splitlines():
        key, word, mix, da, folded = line.split("\t")
        if key not in targets:
            continue
        trace = paths(key, word, mapping, score)
        if not trace:
            continue
        feats = {
            "mix": float(mix),
            "da": soften(float(da)),
            "folded": soften(float(folded)),
            "length": len(word),
        }
        for tag in trace[1]:
            feats[tag] = feats.get(tag, 0) + 1
        rows[key].append((word, feats))
    return rows


def fit(rows, labels, scores):
    # Each group has one target word among plausible competing spellings.
    # Fit a regularized conditional logit using Adam with a fixed full batch.
    good = {
        key: vs for key, vs in rows.items() if len(vs) > 1 and any(w == labels[key] for w, _ in vs)
    }
    names = list(scores)
    cols = {n: i for i, n in enumerate(names)}
    X = np.zeros((sum(len(v) for v in good.values()), len(names)))
    group = np.zeros(len(X), int)
    y = np.zeros(len(X))
    offset = 0
    for g, (key, values) in enumerate(good.items()):
        for word, feats in values:
            for f, v in feats.items():
                X[offset, cols[f]] = v
            group[offset] = g
            y[offset] = float(word == labels[key])
            offset += 1
    print("Training", len(good), "contrast sets,", len(X), "candidate spellings")
    w = np.array(list(scores.values()), float)
    penalty = np.array(
        [
            {
                "mix": 22.0,
                "da": 36.0,
                "folded": 36.0,
                "length": 24.0,
                "article": 12.0,
                "split": 12.0,
            }.get(n, 4.5)
            for n in names
        ]
    )
    z = w.copy()
    # Compact sparse design matrix, no GPU or large training libraries needed.
    r, c = X.nonzero()
    v = X[r, c]
    moment = 0.0
    var = 0.0
    for i in range(1, 321):
        logits = np.bincount(r, v * z[c], minlength=len(y))
        m = np.full(len(good), -np.inf)
        np.maximum.at(m, group, logits)
        expon = np.exp(logits - m[group])
        pred = expon / np.bincount(group, expon)[group]
        grad = np.bincount(c, v * (pred - y)[r], minlength=len(z)) + penalty * (z - w)
        moment = 0.9 * moment + 0.1 * grad
        var = 0.999 * var + 0.001 * grad * grad
        z -= 0.045 * (moment / (1 - 0.9**i)) / (np.sqrt(var / (1 - 0.999**i)) + 1e-9)
    fit = dict(zip(names, map(float, z)))
    print("Learned features", {k: round(q, 3) for k, q in fit.items() if isinstance(k, str)})
    return fit


def init(mapping):
    weights = {
        "mix": 0.23,
        "da": 0.20,
        "folded": 0.10,
        "length": 0.0,
        "article": 1.9,
        "split": -1.55,
    }
    for t, arabic in mapping.items():
        for i, a in enumerate(arabic):
            for pos in [0, 1, 2]:
                weights[t, a, pos] = -prior(t, a, i, pos)
    return weights


if __name__ == "__main__":
    targets = seeds(Path(sys.argv[1]))
    mapping = table(Path("tokens.tsv"))
    initial = init(mapping)
    rows = samples(Path("candidates"), targets, mapping, initial)
    weights = fit(rows, targets, initial)
    weights["mix"] = max(0.04, weights["mix"])
    with Path(sys.argv[2]).open("w") as out:
        print(
            """// Generated by training/fit.py. Positions are initial, medial, final.
#pragma once
#include <array>
#include <string_view>
namespace laren::core::trained {
struct Mapping {
    std::string_view latin;
    std::u32string_view arabic;
    std::array<double,3> cost;
};""",
            file=out,
        )
        for f in ["mix", "da", "folded", "length", "article", "split"]:
            print(f"inline constexpr double {f} = {weights[f]:.7f};", file=out)
        print("inline constexpr Mapping scores[] = {", file=out)
        for token, letters in sorted(mapping.items()):
            for value in letters:
                # Normalize negative zero so candidate ordering cannot change
                # the byte representation of numerically identical tables.
                costs = ", ".join(f"{-weights[token, value, pos]:z.7f}" for pos in (0, 1, 2))
                print('    {"' + token + '", U"' + value + '", {' + costs + "}},", file=out)
        print("};\n} // namespace laren::core::trained", file=out)

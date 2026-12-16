"""Bind the retained complete-install launcher to its exact current players."""

import re

PLAYERS = ('AlphaAnthology.exe', 'AlphaPublicity.exe', 'AlphaMax.exe',
           'AlphaSaturn.exe', 'AlphaDreamcast.exe', 'AlphaNaomi.exe',
           'data/handheld/retroarch/retroarch.exe', 'SDL3.dll')


def checked_players(players):
    if set(players) != set(PLAYERS) or any(
            not re.fullmatch('[0-9a-f]{64}', value) for value in players.values()):
        raise ValueError('The launcher needs the complete current player/DLL inventory')


def launcher_bytes(template, players):
    checked_players(players)
    text = template.decode('ascii').replace('\r\n', '\n')
    first = '\ncall :digest "AlphaAnthology.exe" '
    last = '\nstart "" "%~dp0AlphaAnthology.exe"'
    if text.count(first) != 1 or text.count(last) != 1:
        raise ValueError('The retained launcher component-check boundaries changed')
    start, end = text.index(first), text.index(last)
    if end <= start:
        raise ValueError('Invalid retained launcher order')
    checks = ''.join('\ncall :digest "'+name.replace('/', '\\')+'" "'+players[name]+
                     '"\nif errorlevel 1 goto incomplete' for name in PLAYERS)
    result = (text[:start] + checks + text[end:]).replace('\n', '\r\n').encode('ascii')
    verify_launcher(result, players)
    return result


def verify_launcher(payload, players):
    checked_players(players)
    text = payload.decode('ascii').replace('\r\n', '\n')
    rows = re.findall(r'^call :digest "([^"]+)" "([0-9a-f]{64})"$', text, re.M)
    expected = {name.replace('/', '\\'): digest for name, digest in players.items()}
    if len(rows) != len(expected) or dict(rows) != expected:
        raise ValueError('The launcher contains stale, missing or duplicated component hashes')
    if any('call :digest "'+name+'" "'+digest+'"\nif errorlevel 1 goto incomplete'
           not in text for name, digest in expected.items()):
        raise ValueError('A launcher component failure does not stop startup')


"""Exact Gold-only recovery adapter: PC Select/Back supplies original PS2 L2."""
READ_OLD='        const uint32_t value = R8(c, ea1);'
READ_NEW='        const uint32_t value = ((~R16(c, 0x804020u)) >> 12) & 3u; // GOLD_PS2_L2_155: Select/Back, not Start.'
OR_OLD='        const uint32_t result = R16(c, ea1) | c.d[1];'
OR_NEW='        const uint32_t result = (R16(c, ea1) & ((c.d[1] & 0x8000u) ? 0x000Fu : 0xFFFFu)) | c.d[1]; // GOLD_PS2_L2_155: L2 bypasses attacks.'
SITES=[('000998','00099C',READ_OLD,READ_NEW),('0009A2','0009A6',OR_OLD,OR_NEW),('0009B4','0009B8',READ_OLD,READ_NEW),('0009BE','0009C2',OR_OLD,OR_NEW)]
def transform(text,apply):
 for at,end,old,new in SITES:
  first=text.index('    // '+at+':');last=text.index('    // '+end+':',first);part=text[first:last]
  assert part.count(new if new in part else old)==1
  if apply:
   if new not in part:part=part.replace(old,new)
  elif new in part:part=part.replace(new,old)
  text=text[:first]+part+text[last:]
 return text

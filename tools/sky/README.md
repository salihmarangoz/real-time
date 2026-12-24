# tools/sky: the storm's body

`storm.py` simulates a cumulonimbus (moist deep convection, PyTorch on the GPU), `pack.py` turns one moment of it into
`assets/sky/storm.bin`: a signed distance field in the city's frame. The present file was made with (Python with torch, numpy, scipy and Pillow):

    python3 tools/sky/storm.py --cell 100 --minutes 50 --shear 14 --out work/sky/c      # 3.5 minutes, 1.7 GB; a picture every 5 minutes of storm
    python3 tools/sky/pack.py work/sky/c_035.npz assets/sky/storm.bin --env .35         # half a minute

`--env` keeps some of what was cloud a while ago (fuller, softer; 0: only the moment), `--least` drops lumps smaller than so many km3, `--top` squeezes the
anvil below that height. Another moment or another seed is another storm: then the canyon (`CAN` in `shaders/sky/storm.comp`)
and the storm's cameras (`src/sky/`) need a look.

Billows, the deck over the city and the lobes of the base are added when the demo loads (`shaders/sky/storm.comp`), the
finest detail while it draws (`shaders/sky/cloud.glsl`).

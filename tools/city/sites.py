"""What stands where: OSM objects the modelled landmarks replace, and the kind of every other historic building."""
import numpy as np, shapely
# where the storm's cameras look closely: x, z, offset. Detail of the buildings follows the smallest distance + offset
FOCUS = [(0, 0, 0), (-545, -1600, 300), (-360, -1760, 600), (-1000, -1300, 1100), (-1180, -870, 800)]
KIOSK = 180546853                                              # entrance of the cistern: one storey; moved 4 m back, so that the well at the origin is free
# lawns OSM doesn't have. The Hippodrome's two beds run beside its axis, from the walled obelisk to the German Fountain; the others lie round the Milion
_W, _D, _N = np.array([-259.8, 328.1]), np.array([.6290, -.7774]), np.array([.7774, .6290])
def hippo(s, o): return tuple(_W + _D * s + _N * o)              # metres along the axis, metres towards the mosque
LAWNS = [[hippo(a, o0), hippo(b, o0), hippo(b, o1), hippo(a, o1)] for o0, o1 in ((-20, -13.5), (13, 18)) for a, b in ((-8, 38), (46, 94), (102, 149), (157, 214))] + [
    [(-25.9, 16.3), (-4, 16.3), (2.6, 34.5), (-5, 44.6), (-18.6, 47.4), (-32.6, 47.4)], [(8.1, 6), (16.0, 12.8), (13.8, 29), (9.4, 30.6), (4.4, 17)]]
TREES = [hippo(s, -16.7) for s in (-4, 8, 21, 33, 51, 64, 78, 90, 107, 121, 134, 146, 161, 174, 188, 203)] + [hippo(s, 15.5) for s in (-2, 14, 30, 58, 82, 112, 138, 166, 190, 208)] + [
    (-24, 22), (-14, 21), (-26, 34), (-15, 32), (-5, 29), (-22, 43), (-10, 42), (9.5, 12), (12, 22),
    (104, -66), (112, -52), (96, -48), (101, -32), (90, -30), (108, -18), (93, -12), (118, -78), (128, -88), (138, -96), (212, 74), (222, 62), (196, 88), (262, -46), (270, -32), (276, -58), (205, 55), (110, 70), (100, 78), (118, 86), (252, 40), (244, 52)]      # the last row: gardens of Hagia Sophia
# modelled one by one: Hagia Sophia, tombs, school, fountain house; Sultanahmet + pavilion; Suleymaniye; New Mosque; Fatih; Nuruosmaniye;
# Tower of Justice; Beyazit Tower; Galata Tower; Maiden's Tower; Camlica tower and mosque; obelisks; Hagia Irene; Grand Bazaar; bridges
CLEAR_IDS = {109862851, 227758675, 305585921, 335371711, 335371713, 335371715, 18055570, 1564032, 7574356, 1661399, 335402653, 639302102, 23236783,
             4429796, 103821246, 722961117, 7534888, 1120852417, 1120852418, 1153684927,
             109738924, 109738926, 109738930, 109836394, 109836395, 132277807, 709381141, 109864688, 32396432, 776274478, 18161438, 4742554, 303807317,
             280961352, 403255158, 403376607, 619249707, 16512008, 949665670, 23276526}
_at = lambda a, b, t: shapely.LineString([a, b]).interpolate(t).buffer(34)
CLEAR_ZONES = [_at((4265.5, -4734.5), (5228.5, -3515.0), 231), _at((4265.5, -4734.5), (5228.5, -3515.0), 1305), _at((6414.5, -9178.5), (7573.0, -9250.0), 36), _at((6414.5, -9178.5), (7573.0, -9250.0), 1126), shapely.Point(2204, -1409).buffer(60), shapely.LineString([(-1217, -1217), (-677, -1961)]).buffer(22)]
MOSQUES = {7656706, 12342892, 7318379, 7328116, 175518494, 498861874, 498861735, 7328115}      # also built by mosques.py
def _k(kind, s): return {int(i): kind for i in s.split()}
KIND = {
    # tomb: one dome on an octagon or square
    **_k("tomb", "103953125 329062194 527580309 111002463 333885296 329063100 333112194 499944929 165574764 1465652948 1204498299 327139097 519572403 331191334 571702706 1197779763 526875920 1197780727 1183739769 1395835665 530624263 530624260 530624261 1317516482 733808433 1111181701 733808430 662138951 527862160 933878"),
    # bath: a few big domes among small ones
    **_k("bath", "151790453 264995629 311662190 330345877 331670311 335358609 112659195 110234151 165574783 520568808 523879840 247442900 330785753 329090789 247862537 572371948 571710188 1036514152 329234554 518663858 523095816 333933194 534081938 342959453"),
    # domed: madrasas, soup kitchens, hospitals, libraries, bedestens: rows of lead domes around a court
    **_k("domed", "329082241 103953128 112174284 330518171 499944905 6390364 1564031 18146537 333124158 329102158 331671217 110234148 240079796 110239773 110311560 1558808 1558807 1558805 7567583 7567584 7567586 7567587 7656703 1558761 110313596 7591335 165574886 329101313 329089871 329094469 9659479 4465521 4465524 4465522 4465523 7531139 7531138 7531137 331190425 331243830 329086625 7656456 331244574 331190249 331246713 5825848 18146776 334023717 329204910 15977902 19747359 7527857 527156399 522510649 330345788 331247378 333932661 165521621 335402652 335402654 32396205 24234971"),
    **_k("kitchen", "32396096"), **_k("harem", "4743322"),
    # tile / lead: stone walls with a tiled or lead-covered hipped roof (made by mkbuildings)
    **_k("tile", "313129863 7527858 260976832 7527661 386608166 386608165 386608171 112659191 109980659 7574360 7572044 7520631 8120955 319020883 103339340 329227859"),
    **_k("lead", "32396111 32396154 32396231 32396254 32396266 32396296 103907772 103907788 103907794 103907804 103907817 103907818 194486639 194486642 261824324 335402649 335402670 335402671 335415776 969327995 969865284 969865285 103339339 303491953 112174319 110017005 110016988")}
BYZANTINE = ("Küçük Ayasofya", "Zeyrek Molla", "Kariye", "Eski İmaret", "Kalenderhane", "Bodrum", "Gül Cami", "Fethiye", "Vefa Kilise", "İmrahor", "Atik Mustafa Paşa", "Fenari İsa", "Hirami")
def kind_of(oid, area=0, corners=0, roundness=0, r=0):
    """historic kind of an OSM building, or None; unnamed small octagons in the old districts are tombs and fountain houses"""
    if oid in KIND: return KIND[oid]
    return "tomb" if 45 < area < 420 and corners >= 7 and roundness > .9 and r < 4200 else None

# Cost of the kernel step per stage (PDaSEN)

Per stage per step, no divides and no square roots: interpolate 5 parameters (5 sub, 5 mul, 5 add); Gab = r|r|
(1 abs, 1 mul); d1, dm (2 mul, 4 add); n1, nm and b1, b2 (4 mul, 6 add); Fb and Fa (5 mul, 4 add): about 34
multiply-adds in fp64 lanes. At set: 1 sqrt and 2 divides per stage. The old direct-form path was about 21 plus 5
conversions. The last step of a ramp and every immediate set write the target map instead (no arithmetic).

# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

import numpy as np


def sampleAndHold(in0, trig, state, isInterleave):
    """Golden model of DSPLIB_sampleAndHold for one exec call.

    A nonzero trigger takes the input sample as the new held value of the channel. Every output
    sample is the held value. A trigger dimension of 1 broadcasts over channels or samples.

    Args:
        in0 (np.ndarray): [numChannels, numSamples] input
        trig (np.ndarray): [trigChannels, trigSamples] integer trigger of the input's width (signed or unsigned),
                           trigChannels is 1 or numChannels and trigSamples is 1 or numSamples
        state (np.ndarray): [numChannels] held value per channel, updated in place for the next exec call
        isInterleave (int): flag, set for interleaved output instead of non-interleaved

    Returns:
        np.ndarray: interleaved     -> [numSamples, numChannels]
                    non-interleaved -> [numChannels, numSamples]

    """
    numChannels, numSamples = in0.shape
    trigChannels, trigSamples = trig.shape
    if trigChannels not in (1, numChannels) or trigSamples not in (1, numSamples):
        raise ValueError("trigger shape %s does not match input shape %s" % (trig.shape, in0.shape))
    if trig.dtype.kind not in "iu" or trig.dtype.itemsize != in0.dtype.itemsize:
        raise ValueError("trigger type %s does not match input type %s" % (trig.dtype, in0.dtype))

    out = np.empty_like(in0)
    for c in range(numChannels):
        tc = 0 if trigChannels == 1 else c
        for n in range(numSamples):
            tn = 0 if trigSamples == 1 else n
            if trig[tc, tn] != 0:
                state[c] = in0[c, n]
            out[c, n] = state[c]

    if isInterleave == 1:
        return out.T.copy()
    elif isInterleave == 0:
        return out
    raise ValueError("invalid isInterleave " + str(isInterleave))

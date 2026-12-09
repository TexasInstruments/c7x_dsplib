# Copyright (C) 2026 Texas Instruments Incorporated
#
# SPDX-License-Identifier: Apache-2.0

"""
Multiplier reference model

Numpy reference for DSPLIB_multiplier. Three operations, selected from reduceRows and the row counts:

- reduction (reduceRows = 1): product over every row of every input, one output row
- row vector * matrix (reduceRows = 0, two inputs, first input has one row): out[r] = in0[0] * in1[r]
- column vector * matrix (reduceRows = 0, two inputs, first input has one column): out[r][c] = in0[r] * in1[r][c]
- elementwise product (reduceRows = 0 otherwise): out[r] = prod_i in_i[r]
"""

import numpy as np
from typing import List


def get_out_rows(in_rows_list: List[int], reduce_rows: bool) -> int:
    """Number of output rows the kernel produces for the given input row counts."""
    if reduce_rows:
        return 1
    if len(in_rows_list) == 2 and in_rows_list[0] == 1:
        return in_rows_list[1]
    return in_rows_list[0]





def multiplier(
    individual_inputs: List[np.ndarray],
    is_interleave: bool,
    reduce_rows: bool,
    col_vector: bool = False,
) -> np.ndarray:
    """
    Reference output of the kernel.

    Args:
        individual_inputs: one array per input.
                           - is_interleave=True:  shape (cols, rows)
                           - is_interleave=False: shape (rows, cols)
        is_interleave: layout of all inputs and of the output
        reduce_rows: product over all rows into one output row
        col_vector: the first input has a single column (column vector * matrix, two inputs)

    Returns:
        Output array in the same layout as the inputs (float64 accumulation, cast back to the input dtype).
    """
    if len(individual_inputs) == 0:
        raise ValueError("At least one input buffer is required")

    dtype = individual_inputs[0].dtype
    # work in row-major (rows, cols), accumulate in float64
    planar = [(x.T if is_interleave else x).astype(np.float64) for x in individual_inputs]
    in_rows = [p.shape[0] for p in planar]

    if reduce_rows:
        out = np.ones((1, planar[0].shape[1]), dtype=np.float64)
        for p in planar:
            out[0] *= np.prod(p, axis=0)
    elif col_vector:
        out = planar[0] * planar[1]  # column vector (R x 1) broadcast over the columns
    elif len(planar) == 2 and in_rows[0] == 1 and in_rows[1] > 1:
        out = planar[0][0][np.newaxis, :] * planar[1]  # row vector broadcast over the rows
    else:
        if any(c != in_rows[0] for c in in_rows):
            raise ValueError("row counts must match for an elementwise product")
        out = planar[0].copy()
        for p in planar[1:]:
            out *= p

    out = out.astype(dtype)
    return out.T if is_interleave else out


def generate_inputs(
    in_rows_list: List[int],
    num_cols: int,
    dtype: str,
    is_interleave: bool,
    min_val: float = -2.0,
    max_val: float = 2.0,
    seed: int = None,
    col_vector: bool = False,
) -> List[np.ndarray]:
    """Random input buffers, one per entry of in_rows_list, in the storage layout of the kernel.
    With col_vector the first input has a single column instead of num_cols."""
    if seed is not None:
        np.random.seed(seed)

    np_dtype = np.float32 if dtype.startswith("f") else np.float64

    individual_inputs = []
    for idx, num_rows in enumerate(in_rows_list):
        cols = 1 if (col_vector and idx == 0) else num_cols
        shape = (cols, num_rows) if is_interleave else (num_rows, cols)
        individual_inputs.append(
            np.random.uniform(low=min_val, high=max_val, size=shape).astype(np_dtype)
        )
    return individual_inputs

import pytest
import numpy
from lima import processlib


def test_square_regular_2x2():
    """
    Test a binning 2x2 with a share input.

    The binning is regular as every bins have the same size.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 2
    b.mYFactor = 2

    src = processlib.Data()
    src.buffer = numpy.arange(4 * 4, dtype=numpy.ushort).reshape((4, 4))
    dst = b.process(src)
    expected = numpy.array([[10, 18], [42, 50]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_square_regular_3x3():
    """
    Test a binning 3x3 with a share input.

    The binning is regular as every bins have the same size.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 3

    src = processlib.Data()
    src.buffer = numpy.arange(6 * 6, dtype=numpy.ushort).reshape((6, 6))
    dst = b.process(src)
    expected = numpy.array([[63, 90], [225, 252]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_rect_3x2():
    """
    Test a binning with rect bins and rect input.

    The binning is regular as every bins have the same size.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 2

    src = processlib.Data()
    src.buffer = numpy.arange(6 * 4, dtype=numpy.ushort).reshape((4, 6))
    dst = b.process(src)
    expected = numpy.array([[24, 42], [96, 114]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_non_regular_2x2():
    """
    Test a binning with rect bins and rect input.

    The binning is non regular as the input is not a multiple of the binning.

    The result is clopped to only use full bins.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 2
    b.mYFactor = 2

    src = processlib.Data()
    src.buffer = numpy.ones(5 * 5, dtype=numpy.ushort).reshape((5, 5))
    dst = b.process(src)
    expected = numpy.array([[4, 4], [4, 4]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_non_regular_3x3():
    """
    Test a binning with rect bins and rect input.

    The binning is non regular as the input is not a multiple of the binning.

    The result is clopped to only use full bins.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 3

    src = processlib.Data()
    src.buffer = numpy.ones(8 * 8, dtype=numpy.ushort).reshape((8, 8))
    dst = b.process(src)
    expected = numpy.array([[9, 9], [9, 9]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_factor_not_set_raises():
    """
    Errors raised by process() are translated into Python exceptions.
    """
    b = processlib.Tasks.Binning()
    src = processlib.Data()
    src.buffer = numpy.ones((4, 4), dtype=numpy.ushort)
    with pytest.raises(processlib.ProcessException, match="Factor as not been set"):
        b.process(src)
    with pytest.raises(RuntimeError):
        b.process(src)


def test_regular_mean():
    """
    Test a binning with squre bins and input.

    The binning is regular as every bins have the same size.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 3
    b.mOperation = processlib.Tasks.Binning.Operation.MEAN

    src = processlib.Data()
    src.buffer = numpy.arange(6 * 6, dtype=numpy.ushort).reshape((6, 6))
    dst = b.process(src)
    expected = numpy.array([[63, 90], [225, 252]]) // 9
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_non_regular_mean():
    """
    Test a binning with rect bins and rect input.

    The binning is non regular as the input is not a multiple of the binning.

    The result is clopped to only use full bins.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 3
    b.mOperation = processlib.Tasks.Binning.Operation.MEAN

    src = processlib.Data()
    src.buffer = numpy.ones(8 * 8, dtype=numpy.ushort).reshape((8, 8))
    dst = b.process(src)
    expected = numpy.array([[1, 1], [1, 1]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_rect_mean():
    """
    Test a binning with rect bins and rect input.

    Check that there is no swap between height and width params.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 3
    b.mYFactor = 2
    b.mOperation = processlib.Tasks.Binning.Operation.MEAN

    src = processlib.Data()
    src.buffer = numpy.arange(6 * 4, dtype=numpy.ushort).reshape((4, 6))
    dst = b.process(src)
    expected = numpy.array([[24, 42], [96, 114]]) // 6
    numpy.testing.assert_almost_equal(dst.buffer, expected)


def test_overflow_mean():
    """
    Check that there is no overflow during the mean reduction.

    The input and output are still UINT8.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = 2
    b.mYFactor = 2
    b.mOperation = processlib.Tasks.Binning.Operation.MEAN

    src = processlib.Data()
    src.buffer = numpy.array([[255, 255], [255, 251]], dtype=numpy.uint8)
    dst = b.process(src)
    expected = numpy.array([[254]])
    numpy.testing.assert_almost_equal(dst.buffer, expected)
    assert dst.buffer.dtype == numpy.uint8


@pytest.mark.parametrize(
    "input_shape, bin_shape, expected_result, expected_shape",
    [
        pytest.param((1024, 1024), (2, 2), 1, (512, 512), id="big_square"),
        pytest.param((2048, 1024), (2, 2), 1, (1024, 512), id="big_rect"),
        pytest.param((1024, 2048), (2, 2), 1, (512, 1024), id="big_rect2"),
    ],
)
def test_mean_robustness(input_shape, bin_shape, expected_result, expected_shape):
    """
    Check that there is no menory corruption.
    """
    b = processlib.Tasks.Binning()
    b.mXFactor = bin_shape[0]
    b.mYFactor = bin_shape[1]
    b.mOperation = processlib.Tasks.Binning.Operation.MEAN

    src = processlib.Data()
    src.buffer = numpy.ones(input_shape, dtype=numpy.uint8)
    dst = b.process(src)
    assert dst.buffer.dtype == numpy.uint8
    if expected_shape is not None:
        assert dst.buffer.shape == expected_shape
    if expected_result is not None:
        numpy.testing.assert_allclose(dst.buffer, expected_result)


# ---------------------------------------------------------------------------
# Anti-aliasing binning
# ---------------------------------------------------------------------------

KAISER_BETA = 6.20426


def _firwin(numtaps, cutoff, beta=KAISER_BETA):
    """Reference of scipy.signal.firwin(numtaps, cutoff, window=("kaiser", beta), fs=1.0)"""
    c = 2 * cutoff
    m = numpy.arange(numtaps) - 0.5 * (numtaps - 1)
    h = c * numpy.sinc(c * m) * numpy.kaiser(numtaps, beta)
    return h / h.sum()


def _filter_decimate_1d(img, kernel, factor, axis):
    """Reference filter + decimation along one axis, mirror ("symmetric") borders"""
    L = len(kernel)
    n_out = img.shape[axis] // factor
    x0 = (factor - L) // 2
    pad = max(L, factor) + abs(x0)
    padding = [(0, 0)] * img.ndim
    padding[axis] = (pad, pad)
    p = numpy.pad(img.astype(numpy.float64), padding, mode="symmetric")
    out = numpy.zeros_like(numpy.take(p, range(n_out), axis=axis))
    for k, c in enumerate(kernel):
        idx = numpy.arange(n_out) * factor + x0 + k + pad
        out += c * numpy.take(p, idx, axis=axis)
    return out


def _reference(img, kx, ky, xfactor, yfactor):
    tmp = _filter_decimate_1d(img, ky, yfactor, axis=0)
    return _filter_decimate_1d(tmp, kx, xfactor, axis=1)


def _antialias_task(xfactor, yfactor, operation="ANTIALIAS"):
    b = processlib.Tasks.Binning()
    b.mXFactor = xfactor
    b.mYFactor = yfactor
    b.mOperation = getattr(processlib.Tasks.Binning.Operation, operation)
    return b


@pytest.mark.parametrize(
    "numtaps, cutoff, beta",
    [(65, 7 / 32, KAISER_BETA), (97, 7 / 48, KAISER_BETA), (40, 0.05, 3.0), (1, 0.25, 0.0)],
)
def test_firwin(numtaps, cutoff, beta):
    k = processlib.Tasks.Binning.firwin(numtaps, cutoff, beta)
    numpy.testing.assert_allclose(k, _firwin(numtaps, cutoff, beta), rtol=1e-9, atol=1e-14)


@pytest.mark.parametrize("factor, numtaps, cutoff", [(2, 65, 7 / 32), (3, 97, 7 / 48)])
def test_antialias_default_kernel(factor, numtaps, cutoff):
    b = _antialias_task(factor, factor)
    numpy.testing.assert_allclose(b.getEffectiveKernel(factor), _firwin(numtaps, cutoff), rtol=1e-9, atol=1e-14)
    # No filtering along an axis that is not binned
    assert b.getEffectiveKernel(1) == [1.0]


def test_antialias_mean_kernel():
    b = _antialias_task(3, 3, "MEAN_ANTIALIAS")
    expected = numpy.convolve(numpy.ones(3) / 3, _firwin(97, 7 / 48))
    numpy.testing.assert_allclose(b.getEffectiveKernel(3), expected, rtol=1e-9, atol=1e-14)


def test_antialias_no_default_for_large_factor():
    b = _antialias_task(4, 4)
    src = processlib.Data()
    src.buffer = numpy.ones((64, 64), dtype=numpy.float32)
    # Note: errors raised by process() are not translated to Python exceptions
    with pytest.raises(ValueError):
        b.getEffectiveKernel(4)
    b.mFilterNumTaps = 129
    b.mFilterCutoff = 7 / 64
    dst = b.process(src)
    assert dst.buffer.shape == (16, 16)
    numpy.testing.assert_allclose(dst.buffer, 1.0, rtol=1e-5)


@pytest.mark.parametrize("operation", ["ANTIALIAS", "MEAN_ANTIALIAS"])
@pytest.mark.parametrize(
    "shape, xfactor, yfactor",
    [((60, 90), 3, 3), ((64, 48), 2, 2), ((61, 47), 2, 3), ((50, 40), 1, 2), ((20, 20), 3, 3)],
)
def test_antialias_vs_reference(operation, shape, xfactor, yfactor):
    rng = numpy.random.default_rng(0)
    img = rng.uniform(0, 1000, size=shape)
    b = _antialias_task(xfactor, yfactor, operation)
    kx = b.getEffectiveKernel(xfactor)
    ky = b.getEffectiveKernel(yfactor)

    src = processlib.Data()
    src.buffer = img.astype(numpy.float64)
    dst = b.process(src)
    expected = _reference(img, kx, ky, xfactor, yfactor)
    assert dst.buffer.dtype == numpy.float64
    assert dst.buffer.shape == (shape[0] // yfactor, shape[1] // xfactor)
    numpy.testing.assert_allclose(dst.buffer, expected, rtol=1e-10, atol=1e-9)


def test_antialias_uint16_rounding_and_clamping():
    # A step edge produces ringing (negative lobes): output must be clamped
    img = numpy.zeros((96, 96), dtype=numpy.uint16)
    img[:, 48:] = 65535
    b = _antialias_task(3, 3)
    src = processlib.Data()
    src.buffer = img
    dst = b.process(src)
    assert dst.buffer.dtype == numpy.uint16
    expected = _reference(img, b.getEffectiveKernel(3), b.getEffectiveKernel(3), 3, 3)
    expected = numpy.clip(numpy.floor(expected + 0.5), 0, 65535)
    numpy.testing.assert_array_equal(dst.buffer, expected)


@pytest.mark.parametrize("in_place", [True, False])
@pytest.mark.parametrize("operation", ["ANTIALIAS", "MEAN_ANTIALIAS"])
def test_antialias_constant_image(operation, in_place):
    src = processlib.Data()
    src.buffer = numpy.full((100, 100), 1234, dtype=numpy.uint16)
    b = _antialias_task(2, 2, operation)
    b.setProcessingInPlace(in_place)
    dst = b.process(src)
    assert dst.buffer.shape == (50, 50)
    numpy.testing.assert_array_equal(dst.buffer, 1234)


def test_antialias_custom_kernel():
    b = _antialias_task(2, 2)
    # A box kernel through the filter path gives back the binmean (unnormalized input)
    b.setFilterKernel([2, 2])
    numpy.testing.assert_allclose(b.getEffectiveKernel(2), [0.5, 0.5])
    src = processlib.Data()
    img = numpy.arange(6 * 4, dtype=numpy.float64).reshape((4, 6))
    src.buffer = img.copy()
    dst = b.process(src)
    expected = img.reshape(2, 2, 3, 2).mean(axis=(1, 3))
    numpy.testing.assert_allclose(dst.buffer, expected)
    # Empty kernel restores the default design
    b.setFilterKernel([])
    assert len(b.getEffectiveKernel(2)) == 65
    with pytest.raises(ValueError):
        b.setFilterKernel([1, -1])

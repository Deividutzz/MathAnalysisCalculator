using System.Runtime.InteropServices;

namespace MathEngine.Infrastructure.Engine.Native;

internal enum NativeMathEngineStatus
{
    Success = 0,
    BufferTooSmall = 1,
    InvalidArgument = 2,
    ParseError = 3,
    UnsupportedOperation = 4,
    InternalError = 5
}

internal static class NativeMethods
{
    private const string LibraryName = "MathEngineNative";

    [DllImport(LibraryName, EntryPoint = "math_engine_differentiate", CallingConvention = CallingConvention.Cdecl)]
    internal static extern NativeMathEngineStatus Differentiate(
        [In] byte[] expressionUtf8,
        nuint expressionLength,
        byte variable,
        [Out] byte[]? resultUtf8,
        nuint resultCapacity,
        out nuint resultRequired);
}

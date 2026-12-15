using System.Text;
using MathEngine.Application.Abstractions;
using MathEngine.Application.Contracts;

namespace MathEngine.Infrastructure.Engine.Native;

public sealed class NativeExpressionEngine : IExpressionEngine
{
    private const int MaxExpressionBytes = 4096;
    private const int MaxResultBytes = 1024 * 1024;

    public string Differentiate(string expression, char variable)
    {
        if (string.IsNullOrWhiteSpace(expression))
        {
            throw new ExpressionEngineException("Enter an expression first.");
        }

        if (variable is not ('x' or 'y' or 'z' or 'u'))
        {
            throw new ExpressionEngineException("Variable must be x, y, z, or u.");
        }

        var expressionBytes = Encoding.UTF8.GetBytes(expression);
        if (expressionBytes.Length > MaxExpressionBytes)
        {
            throw new ExpressionEngineException("Expression exceeds the 4096-byte limit.");
        }

        try
        {
            var status = NativeMethods.Differentiate(
                expressionBytes,
                (nuint)expressionBytes.Length,
                (byte)variable,
                null,
                0,
                out var resultRequired);

            if (status != NativeMathEngineStatus.BufferTooSmall || resultRequired == 0)
            {
                throw CreateException(status, "Native engine did not provide a result size.");
            }

            if (resultRequired > (nuint)MaxResultBytes)
            {
                throw new ExpressionEngineException("Derivative output exceeds the 1 MiB limit.");
            }

            var resultBytes = new byte[(int)resultRequired];
            status = NativeMethods.Differentiate(
                expressionBytes,
                (nuint)expressionBytes.Length,
                (byte)variable,
                resultBytes,
                (nuint)resultBytes.Length,
                out resultRequired);

            if (resultRequired == 0 || resultRequired > (nuint)resultBytes.Length)
            {
                throw new ExpressionEngineException("Native engine returned an invalid result length.");
            }

            var message = Encoding.UTF8.GetString(resultBytes, 0, (int)resultRequired - 1);
            if (status != NativeMathEngineStatus.Success)
            {
                throw CreateException(status, message);
            }

            return message;
        }
        catch (DllNotFoundException exception)
        {
            throw new ExpressionEngineException(
                "The C++ engine library was not found. Build MathEngineNative with CMake before starting the frontend.",
                exception);
        }
        catch (EntryPointNotFoundException exception)
        {
            throw new ExpressionEngineException(
                "The C++ engine library does not contain the expected differentiation API.",
                exception);
        }
        catch (BadImageFormatException exception)
        {
            throw new ExpressionEngineException(
                "The C++ engine library architecture does not match the frontend process.",
                exception);
        }
    }

    private static ExpressionEngineException CreateException(
        NativeMathEngineStatus status,
        string message)
    {
        var detail = string.IsNullOrWhiteSpace(message)
            ? $"Native engine returned status {status}."
            : message;

        return new ExpressionEngineException(detail);
    }
}

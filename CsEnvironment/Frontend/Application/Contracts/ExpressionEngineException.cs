namespace MathEngine.Application.Contracts;

public sealed class ExpressionEngineException : Exception
{
    public ExpressionEngineException(string message)
        : base(message)
    {
    }

    public ExpressionEngineException(string message, Exception innerException)
        : base(message, innerException)
    {
    }
}

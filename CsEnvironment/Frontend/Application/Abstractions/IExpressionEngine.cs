namespace MathEngine.Application.Abstractions;

public interface IExpressionEngine
{
    string Differentiate(string expression, char variable);
}

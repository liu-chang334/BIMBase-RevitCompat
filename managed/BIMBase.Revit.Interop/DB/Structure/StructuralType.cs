namespace BIMBase.Structure.DB.Structure;

/// <summary>对应 Revit 2027 StructuralType。曲线放置支持 Beam 和 Brace。</summary>
public enum StructuralType : int
{
    NonStructural = 0, Beam = 1, Brace = 2, Column = 3, Footing = 4, UnknownFraming = 5
}

#include "defined_spec.h"

namespace rules
{

DefinedSpec DefinedSpec::parse(const QString &value)
{
    DefinedSpec spec;
    spec.form = value.trimmed();
    const QString &v = spec.form;
    if (v.contains(QLatin1String(" & "))) {
        // Combined forms: every part must be one the server reads, else the whole value stays manual.
        QList<DefinedSpec> parts;
        for (const QString &piece : v.split(QLatin1String(" & "))) {
            const DefinedSpec part = parse(piece);
            if (!part.isSupported() || part.kind == Combined) {
                return spec;
            }
            parts.append(part);
        }
        spec.kind = Combined;
        spec.parts = parts;
        return spec;
    }
    if (v == QLatin1String("Self")) {
        spec.kind = Self;
    } else if (v == QLatin1String("Targeted") || v == QLatin1String("ParentTarget")) {
        spec.kind = Targeted;
    } else if (v == QLatin1String("Enchanted")) {
        spec.kind = Enchanted;
    } else if (v == QLatin1String("Equipped")) {
        spec.kind = Equipped;
    } else if (v == QLatin1String("Remembered")) {
        spec.kind = Remembered;
    } else if (v == QLatin1String("TriggeredCard") || v == QLatin1String("TriggeredCardLKICopy") ||
               v == QLatin1String("TriggeredNewCard") || v == QLatin1String("TriggeredNewCardLKICopy")) {
        spec.kind = Triggered;
    } else if (v == QLatin1String("ChosenCard")) {
        spec.kind = ChosenCard;
    } else if (v == QLatin1String("Imprinted")) {
        spec.kind = Imprinted;
    } else if (v.startsWith(QLatin1String("Valid "))) {
        const QString rest = v.mid(6).trimmed();
        // Combined forms (`A & B`) and zone-scoped forms are not read.
        if (!rest.isEmpty() && !rest.contains(QLatin1Char('&'))) {
            spec.kind = ValidCards;
            spec.selector = ValidSelector::parse(rest);
            spec.selectorErrors = spec.selector.unsupported;
        }
    }
    return spec;
}

QStringList DefinedSpec::reasons(const QString &api, bool allowValid) const
{
    if (kind == ValidCards && allowValid) {
        QStringList out;
        for (const QString &part : selectorErrors) {
            out.append(QStringLiteral("valid:") + part);
        }
        return out;
    }
    if (kind == Combined && !allowValid) {
        for (const DefinedSpec &part : parts) {
            if (part.kind == ValidCards) {
                return {QStringLiteral("defined:%1.%2").arg(api, form)};
            }
        }
    }
    if (kind == Unsupported || kind == ValidCards) {
        return {QStringLiteral("defined:%1.%2").arg(api, form)};
    }
    return {};
}

} // namespace rules

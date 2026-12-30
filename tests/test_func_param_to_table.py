import pytest

@pytest.mark.sphinx("html", testroot="func-param-to-table")
@pytest.mark.copy_components
def test_callback_param_to_table(app):
    # Verify your callback was registered in conf.py's setup()
    listeners = app.events.listeners.get("doctree-resolved", [])
    assert any(l.handler.__name__ == "convert_params_to_table" for l in listeners)

    # Run the Sphinx build and inspect the generated output
    app.build()

    # Check for build warnings/errors
    assert app._warning.getvalue() == ""

    output_html = (app.outdir / "index.html").read_text(encoding="utf-8")

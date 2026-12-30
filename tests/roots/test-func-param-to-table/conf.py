project = 'libudo'

def setup(app):
    from gen_doxygen import gen_doxygen_xml
    from func_param_to_table import (convert_params_to_table, SplitFieldLists)

    app.add_transform(SplitFieldLists)
    app.connect("builder-inited", gen_doxygen_xml)
    app.connect("doctree-resolved", convert_params_to_table)

extensions = [
    'sphinx_rtd_theme',
    'breathe',
]

primary_domain = 'c'

breathe_domain_by_extension = {
    "h": "c",
    "c": "c",
}

import sphinx_rtd_theme
html_theme = 'sphinx_rtd_theme'
html_theme_options = {
    'sticky_navigation': False,
}

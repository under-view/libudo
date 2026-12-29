####################################
# Module generated via Google A.I. #
####################################

from docutils import nodes

def convert_params_to_table(app, doctree, docname):
    """Finds Breathe parameter field_lists and converts them into a 2-column docutils table."""

    project = app.config.project

    # Traverse a copy of the list since we will be replacing nodes in place
    for field_list in list(doctree.traverse(nodes.field_list)):
        param_items = []

        for field in field_list.traverse(nodes.field):
            field_name = field.next_node(nodes.field_name)
            if field_name and field_name.astext().strip() == "Parameters":
                field_body = field.next_node(nodes.field_body)
                if not field_body:
                    continue

                # Breathe typically renders parameters as a bullet_list inside the field_body
                bullet_list = field_body.next_node(nodes.bullet_list)
                if bullet_list:
                    for list_item in bullet_list.traverse(nodes.list_item, include_self=False):
                        # Extract parameter name (usually wrapped in strong, literal, or title_reference)
                        name_node = (
                            list_item.next_node(nodes.strong)
                            or list_item.next_node(nodes.literal)
                            or list_item.next_node(nodes.title_reference)
                        )
                        param_name = name_node.astext().strip() if name_node else ""

                        # Deepcopy the list_item to extract description nodes without mutating the original
                        desc_container = list_item.deepcopy()

                        # Remove the extracted parameter name node from the description copy
                        if name_node:
                            target_node = (
                                desc_container.next_node(nodes.strong)
                                or desc_container.next_node(nodes.literal)
                                or desc_container.next_node(nodes.title_reference)
                            )
                            if target_node and target_node.parent:
                                target_node.parent.remove(target_node)

                        # Clean up Breathe's default " – " or " - " separator at the start of the description
                        first_para = desc_container.next_node(nodes.paragraph)
                        if first_para and len(first_para.children) > 0:
                            first_child = first_para.children[0]
                            if isinstance(first_child, nodes.Text):
                                cleaned_text = first_child.astext().lstrip(" –—-:")
                                first_para.replace(
                                    first_child, nodes.Text(cleaned_text)
                                )

                        param_items.append((param_name, desc_container.children))

        # Only replace the field_list if we successfully extracted parameters
        if param_items:
            table = _build_parameter_table(param_items)
            field_list.replace_self(table)

def _build_parameter_table(param_items):
    """Helper to construct a valid docutils table node from (name, description_nodes) tuples."""
    table = nodes.table()
    tgroup = nodes.tgroup(cols=2)
    table += tgroup

    # Set relative column widths (e.g., 25% for Parameter Name, 75% for Description)
    tgroup += nodes.colspec(colwidth=25)
    tgroup += nodes.colspec(colwidth=75)

    # Table Header
    thead = nodes.thead()
    tgroup += thead
    header_row = nodes.row()

    for header_text in ["Param", "Description"]:
        entry = nodes.entry()
        entry += nodes.paragraph(text=header_text)
        header_row += entry
    thead += header_row

    # Table Body
    tbody = nodes.tbody()
    tgroup += tbody

    for param_name, desc_nodes in param_items:
        row = nodes.row()

        # Column 1: Parameter Name (formatted as inline code/literal)
        name_entry = nodes.entry()
        name_para = nodes.paragraph()
        name_para += nodes.literal(text=param_name)
        name_entry += name_para
        row += name_entry

        # Column 2: Description (preserves rich formatting like links, code blocks, or multiple paragraphs)
        desc_entry = nodes.entry()
        if desc_nodes:
            desc_entry.extend(desc_nodes)
        else:
            desc_entry += nodes.paragraph()
        row += desc_entry

        tbody += row

    return table

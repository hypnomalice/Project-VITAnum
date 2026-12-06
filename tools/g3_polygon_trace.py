"""Original-boundary order in the native projected-polygon trace."""


def triangle_order(count):
    if not 3<=count<=16:raise ValueError('Unexpected clipped polygon vertex count')
    if count==3:return (0,1,2)
    if count==4:return (0,1,2,2,3,0)  # Preserve original quad submission order.
    return tuple(index for i in range(1,count-1) for index in (0,i,i+1))


def boundary_vertices(polygon):
    count=len(polygon['clip']);host=polygon['host'];order=triangle_order(count)
    if len(host)!=len(order):raise ValueError('Unexpected projected polygon triangulation')
    boundary=[None]*count
    for index,vertex in zip(order,host):
        if boundary[index] is not None and boundary[index]!=vertex:
            raise ValueError('A shared projected polygon vertex changed across fan triangles')
        boundary[index]=vertex
    return boundary
